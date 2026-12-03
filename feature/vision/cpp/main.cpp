#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <filesystem>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <stdexcept>
#include <charconv>

#include "FrameSource.h"
#include "Log.h"
#include "Pipeline.h"
#include "ResultPublisher.h"
#include "SyntheticScene.h"
#include "VisionConfig.h"

namespace {

constexpr const char* kTag = "main";

struct Options {
    std::string configPath = "config/vision.json";
    std::string source;
    std::string detector;
    std::string localizer;
    std::string map;
    std::string dumpDir;
    std::string recordFile;
    int maxFrames = -1;
    int verbose = -1;
    bool selftest = false;
    int selftestFrames = 40;
    bool help = false;
};

// 临时地图属于一次进程，避免并行自测相互覆盖，退出时自动清理。
struct TemporaryMap {
    std::string path;
    ~TemporaryMap() {
        if (!path.empty()) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    }
};

int integerArgument(const char* text) {
    const std::string value(text);
    int result = 0;
    const auto parsed = std::from_chars(value.data(), value.data() + value.size(), result);
    if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || result < 0)
        throw std::invalid_argument("需要非负整数参数，实际为：" + value);
    return result;
}

void printUsage() {
    std::printf(
        "vision_node —— 智能车视觉：全局定位 + 目标识别\n"
        "\n"
        "用法: vision_node [选项]\n"
        "  --config <path>     配置文件 (默认 config/vision.json)\n"
        "  --source <s>        帧源：摄像头索引(0) / 视频路径 / synthetic\n"
        "  --map <path>        覆盖地面图案地图\n"
        "  --localizer <b>     floor_pattern | aruco | none\n"
        "  --detector <b>      color | template | none\n"
        "  --max-frames <n>    处理帧数上限 (0=不限)\n"
        "  --dump <dir>        保存带标注的帧（每 10 帧一张）\n"
        "  --record <file>     结果另存 JSONL 文件\n"
        "  --verbose <n>       0 静默 / 1 常规 / 2 调试\n"
        "  --selftest [帧数]   无摄像头自测：合成场地验证定位与识别精度\n"
        "  -h, --help          显示帮助\n");
}

bool parseArgs(int argc, char** argv, Options& opt) {
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto need = [&](const char* name) -> const char* {
            if (i + 1 >= argc) {
                VLOG_ERROR(kTag, "%s 需要一个参数", name);
                return nullptr;
            }
            return argv[++i];
        };
        if (a == "-h" || a == "--help") {
            opt.help = true;
        } else if (a == "--config") {
            if (auto v = need("--config")) opt.configPath = v; else return false;
        } else if (a == "--source") {
            if (auto v = need("--source")) opt.source = v; else return false;
        } else if (a == "--map") {
            if (auto v = need("--map")) opt.map = v; else return false;
        } else if (a == "--localizer") {
            if (auto v = need("--localizer")) opt.localizer = v; else return false;
        } else if (a == "--detector") {
            if (auto v = need("--detector")) opt.detector = v; else return false;
        } else if (a == "--max-frames") {
            if (auto v = need("--max-frames")) opt.maxFrames = integerArgument(v); else return false;
        } else if (a == "--dump") {
            if (auto v = need("--dump")) opt.dumpDir = v; else return false;
        } else if (a == "--record") {
            if (auto v = need("--record")) opt.recordFile = v; else return false;
        } else if (a == "--verbose") {
            if (auto v = need("--verbose")) opt.verbose = integerArgument(v); else return false;
        } else if (a == "--selftest") {
            opt.selftest = true;
            if (i + 1 < argc && argv[i + 1][0] != '-')
                opt.selftestFrames = integerArgument(argv[++i]);
        } else {
            VLOG_ERROR(kTag, "未知参数: %s", a.c_str());
            return false;
        }
    }
    return true;
}

/// 自测：合成一张印刷地面 + 脚本运动，检查定位精度与识别召回。
int runSelftest(const vision::VisionConfig& baseCfg, int frames) {
    using namespace vision;
    std::printf("=== 自测：合成场地 %d 帧 ===\n", frames);

    VisionConfig cfg = baseCfg;
    cfg.localizer.backend = "floor_pattern";
    cfg.localizer.periodMs = 0;
    cfg.detector.periodMs = 0;
    cfg.detector.backend = "color";
    cfg.detector.label = "doll";
    cfg.detector.minAreaPx = 60.0;
    cfg.detector.maxAreaPx = 200000.0;
    cfg.detector.hsv = {0, 12, 110, 80, 168, 180, 110, 80};  // 合成目标的红/橙
    cfg.localizer.minInliers = 15;
    cfg.localizer.maxHypotheses = 6;
    cfg.publisher.toStdout = false;  // 自测不刷屏
    cfg.ledger.enabled = true;
    cfg.synthetic = SyntheticConfig{};  // 自测使用固定基线，不受演示参数影响。

    // 合成地图
    SyntheticScene scene;
    const cv::Size mapSize(1600, 1200);
    if (!scene.build(7, mapSize)) {
        VLOG_ERROR(kTag, "合成地图失败");
        return 1;
    }
    TemporaryMap temporary{cv::tempfile(".png")};
    const std::string& mapPath = temporary.path;
    if (!cv::imwrite(mapPath, scene.texture())) {
        VLOG_ERROR(kTag, "写临时地图失败: %s", mapPath.c_str());
        return 1;
    }
    cfg.localizer.mapImage = mapPath;
    cfg.localizer.fieldWidthM = 3.2;
    cfg.localizer.fieldHeightM = 2.4;
    cfg.localizer.cameraHeightM = 0.5;
    cfg.camera.intrinsics = estimateIntrinsics(cfg.camera.width, cfg.camera.height,
                                               cfg.camera.hfovDeg);

    Pipeline pipeline;
    std::string err;
    if (!pipeline.init(cfg, err)) {
        VLOG_ERROR(kTag, "流水线初始化失败: %s", err.c_str());
        return 1;
    }

    const cv::Point2d targetPos(1.2, 1.4);
    std::vector<double> posErr, yawErr;
    int locOk = 0, detOk = 0, detTotal = 0;
    double worstPos = 0.0;

    for (int i = 0; i < frames; ++i) {
        // 自测固定可见目标的一小段路径；增加采样帧数不会把目标移出视野。
        // 完整路线与失效恢复由独立回归测试及 --source synthetic 演示检查。
        const double progress = static_cast<double>(i) / std::max(1, frames - 1);
        const Pose2D gt{0.4, 0.4 + 0.2 * progress, deg2rad(90.0), true};
        SyntheticOptions opt = syntheticOptions(cfg, i);
        opt.targetGround = targetPos;

        Frame frame;
        cv::Mat sceneImg, grayImg;
        if (!scene.render(gt, cfg.camera.intrinsics,
                          cv::Size(cfg.camera.width, cfg.camera.height), opt, sceneImg, grayImg)) {
            continue;
        }
        frame.bgr = sceneImg;
        frame.index = i;
        frame.stampNs = static_cast<int64_t>(i) * 33000000LL;
        frame.groundTruth = gt;

        PipelineOutput out;
        pipeline.processFrame(frame, out);

        if (out.hasPose) {
            const double e = std::hypot(out.pose.pose.x - gt.x, out.pose.pose.y - gt.y) * 1000.0;
            const double ey = std::abs(rad2deg(wrapPi(out.pose.pose.yaw - gt.yaw)));
            posErr.push_back(e);
            yawErr.push_back(ey);
            worstPos = std::max(worstPos, e);
            if (e < 30.0 && ey < 2.0) locOk += 1;
        }
        detTotal += 1;
        if (!out.detections.empty()) detOk += 1;
    }

    auto median = [](std::vector<double> v) {
        if (v.empty()) return -1.0;
        std::sort(v.begin(), v.end());
        return v[v.size() / 2];
    };

    const int n = std::max(1, frames);
    std::printf("定位成功  : %d/%d (%.0f%%)，误差中位 %.2f mm / 朝向 %.2f deg，最差 %.2f mm\n",
                locOk, n, 100.0 * locOk / n, median(posErr), median(yawErr), worstPos);
    std::printf("识别命中  : %d/%d (%.0f%%)\n", detOk, n, 100.0 * detOk / static_cast<double>(detTotal));

    const int required = static_cast<int>(std::ceil(0.8 * n));
    const bool pass = locOk >= required && detOk >= required;
    std::printf("%s\n", pass ? "SELFTEST PASS" : "SELFTEST FAIL");
    return pass ? 0 : 1;
}

}  // namespace

int runMain(int argc, char** argv) {
    using namespace vision;

    Options opt;
    if (!parseArgs(argc, argv, opt)) {
        printUsage();
        return 2;
    }
    if (opt.help) {
        printUsage();
        return 0;
    }

    std::string warning;
    VisionConfig cfg = loadVisionConfig(opt.configPath, warning);
    if (!warning.empty()) VLOG_WARN(kTag, "%s", warning.c_str());

    if (!opt.source.empty()) cfg.runtime.source = opt.source;
    if (!opt.map.empty()) cfg.localizer.mapImage = opt.map;
    if (!opt.localizer.empty()) cfg.localizer.backend = opt.localizer;
    if (!opt.detector.empty()) cfg.detector.backend = opt.detector;
    if (!opt.dumpDir.empty()) cfg.runtime.dumpDir = opt.dumpDir;
    if (!opt.recordFile.empty()) cfg.publisher.file = opt.recordFile;
    if (opt.maxFrames >= 0) cfg.runtime.maxFrames = opt.maxFrames;
    if (opt.verbose >= 0) cfg.runtime.verbose = opt.verbose;
    Log::setLevel(cfg.runtime.verbose);

    std::string validationError;
    if (!validateVisionConfig(cfg, validationError)) {
        VLOG_ERROR(kTag, "配置错误：%s", validationError.c_str());
        return 2;
    }

    if (opt.selftest) return runSelftest(cfg, std::max(1, opt.selftestFrames));

    // 结果发放（端口未定，默认 stdout）
    std::string sinkErr;
    auto sink = makeSink(cfg.publisher, sinkErr);
    if (!sink) {
        VLOG_ERROR(kTag, "%s", sinkErr.c_str());
        return 1;
    }
    std::string openErr;
    if (!sink->open(openErr)) {
        VLOG_ERROR(kTag, "%s", openErr.c_str());
        return 1;
    }
    VLOG_INFO(kTag, "结果接收端: %s", sink->describe().c_str());

    TemporaryMap temporary;
    if (!opt.map.empty() && !std::filesystem::exists(opt.map)) {
        VLOG_ERROR(kTag, "指定的地图不存在：%s", opt.map.c_str());
        return 2;
    }
    // 所有帧共用一张地图；地图的宽高比与配置的场地一致。
    if (cfg.runtime.source == "synthetic" &&
        (cfg.localizer.mapImage.empty() ||
         !std::filesystem::exists(cfg.localizer.mapImage))) {
        const std::string autoMap = cv::tempfile(".png");
        temporary.path = autoMap;
        const cv::Size mapSize(cfg.synthetic.mapWidthPx,
            static_cast<int>(std::lround(cfg.synthetic.mapWidthPx *
                cfg.localizer.fieldHeightM / cfg.localizer.fieldWidthM)));
        if (writeSyntheticMap(autoMap, cfg.synthetic.seed, mapSize)) {
            cfg.localizer.mapImage = autoMap;
            VLOG_INFO(kTag, "合成源：已生成临时地图 %s", autoMap.c_str());
        } else {
            VLOG_ERROR(kTag, "合成地图生成失败");
            return 1;
        }
    }

    if (cfg.runtime.source == "synthetic" && !cfg.runtime.dumpDir.empty()) {
        std::filesystem::create_directories(cfg.runtime.dumpDir);
        const auto map = cv::imread(cfg.localizer.mapImage);
        if (map.empty() || !cv::imwrite(cfg.runtime.dumpDir + "/map.png", map)) {
            VLOG_ERROR(kTag, "保存合成地图预览失败");
            return 1;
        }
    }

    std::string srcErr;
    auto source = FrameSource::create(cfg, srcErr);
    if (!source) {
        VLOG_ERROR(kTag, "%s", srcErr.c_str());
        return 1;
    }
    VLOG_INFO(kTag, "帧源: %s (%dx%d)", source->describe().c_str(), source->size().width,
              source->size().height);

    Pipeline pipeline;
    std::string err;
    if (!pipeline.init(cfg, err)) {
        VLOG_ERROR(kTag, "%s", err.c_str());
        return 1;
    }
    pipeline.setMapSink(sink.get());

    int processed = 0;
    int posed = 0;
    Frame frame;
    while (source->read(frame)) {
        PipelineOutput out;
        pipeline.processFrame(frame, out);
        if (out.hasPose) ++posed;

        if (!cfg.runtime.dumpDir.empty() && frame.index % cfg.runtime.dumpEveryN == 0) {
            cv::Mat vis = out.image.empty() ? frame.bgr.clone() : out.image.clone();
            for (const auto& d : out.detections) {
                cv::rectangle(vis, d.box, cv::Scalar(0, 255, 0), 2);
                char buf[96];
                std::snprintf(buf, sizeof(buf), "%s %.2f", d.label.c_str(), d.confidence);
                cv::putText(vis, buf, {static_cast<int>(d.box.x), std::max(14, static_cast<int>(d.box.y) - 6)},
                            cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 0), 1, cv::LINE_AA);
            }
            if (out.hasPose) {
                char buf[160];
                std::snprintf(buf, sizeof(buf), "x=%.3f y=%.3f yaw=%.1f conf=%.2f %s", out.pose.pose.x,
                              out.pose.pose.y, rad2deg(out.pose.pose.yaw), out.pose.confidence,
                              out.pose.tracked ? "track" : "global");
                cv::putText(vis, buf, {10, 24}, cv::FONT_HERSHEY_SIMPLEX, 0.6,
                            cv::Scalar(0, 255, 255), 1, cv::LINE_AA);
            }
            std::error_code ec;
            std::filesystem::create_directories(cfg.runtime.dumpDir, ec);
            char name[64];
            std::snprintf(name, sizeof(name), "/f%05d.png", frame.index);
            cv::imwrite(cfg.runtime.dumpDir + name, vis);
        }

        if (cfg.runtime.verbose >= 2 && out.hasPose) {
            VLOG_INFO(kTag, "frame %d pose %s conf=%.2f inl=%d %s", frame.index,
                      toString(out.pose.pose).c_str(), out.pose.confidence, out.pose.inliers,
                      out.pose.tracked ? "(track)" : "(global)");
        }
        ++processed;
        if (cfg.runtime.maxFrames > 0 && processed >= cfg.runtime.maxFrames) break;
    }

    VLOG_INFO(kTag, "结束：处理 %d 帧，定位成功 %d 帧 (%.0f%%)", processed, posed,
              processed > 0 ? 100.0 * posed / processed : 0.0);
    return 0;
}

int main(int argc, char** argv) {
    try {
        return runMain(argc, argv);
    } catch (const std::exception& error) {
        VLOG_ERROR("main", "%s", error.what());
        return 1;
    }
}
