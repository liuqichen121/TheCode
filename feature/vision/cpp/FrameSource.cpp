#include "FrameSource.h"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/videoio.hpp>

#include <cctype>
#include <chrono>

#include "Log.h"
#include "SyntheticScene.h"

namespace vision {
namespace {

constexpr const char* kTag = "source";

int64_t nowNs() {
    using namespace std::chrono;
    return duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count();
}

bool isIntegerString(const std::string& s) {
    if (s.empty()) return false;
    size_t start = (s[0] == '-') ? 1 : 0;
    if (start >= s.size()) return false;
    for (size_t i = start; i < s.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    }
    return true;
}

/// 合成源：脚本化运动 + 已知真值，无摄像头也能跑完整链路。
class SyntheticFrameSource final : public FrameSource {
public:
    explicit SyntheticFrameSource(const VisionConfig& cfg) : cfg_(cfg) {
        size_ = cv::Size(cfg.camera.width, cfg.camera.height);
        // 若指定了地图，就用它渲染，这样 ArUco / 模板后端也能在同一套合成源上验证
        if (!cfg.localizer.mapImage.empty()) {
            cv::Mat map = cv::imread(cfg.localizer.mapImage, cv::IMREAD_COLOR);
            if (!map.empty() && scene_.buildFromImage(map)) {
                built_ = true;
                VLOG_INFO(kTag, "合成源使用地图 %s (%dx%d)", cfg.localizer.mapImage.c_str(),
                          map.cols, map.rows);
            }
        }
        if (!built_) size_ = {};
    }

    bool read(Frame& frame) override {
        if (!built_) return false;
        const double elapsed = static_cast<double>(index_) / cfg_.camera.fps;
        const Pose2D pose = scriptedPose(elapsed, cfg_.synthetic,
                                         cfg_.localizer.fieldWidthM, cfg_.localizer.fieldHeightM);
        const SyntheticOptions opt = syntheticOptions(cfg_, index_);
        cv::Mat bgr, gray;
        if (!scene_.render(pose, cfg_.camera.intrinsics, size_, opt, bgr, gray)) return false;
        frame.bgr = bgr;
        frame.index = index_++;
        // 合成源不与真实时间赛跑：按标称帧率给时间戳，行为与真实相机一致
        const double fps = cfg_.camera.fps > 0 ? cfg_.camera.fps : 30.0;
        frame.stampNs = static_cast<int64_t>((index_ - 1) * 1e9 / fps);
        frame.groundTruth = pose;
        return true;
    }

    cv::Size size() const override { return size_; }
    std::string describe() const override { return "synthetic"; }

private:
    VisionConfig cfg_;
    SyntheticScene scene_;
    cv::Size size_;
    int index_ = 0;
    bool built_ = false;
};

}  // namespace

VideoFrameSource::VideoFrameSource(const std::string& target, const CameraConfig& camera)
    : target_(target) {
    const bool numeric = isIntegerString(target);
    live_ = numeric;
    if (numeric) {
        cap_.open(std::stoi(target));
    } else {
        cap_.open(target);
    }
    if (cap_.isOpened()) {
        if (live_) {
            cap_.set(cv::CAP_PROP_FRAME_WIDTH, camera.width);
            cap_.set(cv::CAP_PROP_FRAME_HEIGHT, camera.height);
            cap_.set(cv::CAP_PROP_FPS, camera.fps);
        }
        fps_ = cap_.get(cv::CAP_PROP_FPS);
        if (fps_ <= 1.0) fps_ = 30.0;
        size_ = cv::Size(static_cast<int>(cap_.get(cv::CAP_PROP_FRAME_WIDTH)),
                         static_cast<int>(cap_.get(cv::CAP_PROP_FRAME_HEIGHT)));
        VLOG_INFO(kTag, "%s opened, %.1f fps", describe().c_str(), fps_);
    } else {
        VLOG_ERROR(kTag, "打开失败: %s", target.c_str());
        size_ = cv::Size(0, 0);
    }
}

bool VideoFrameSource::read(Frame& frame) {
    if (!cap_.isOpened()) return false;
    if (!cap_.read(frame.bgr) || frame.bgr.empty()) {
        if (!isIntegerString(target_)) return false;  // 视频读完
        return false;                                // 摄像头断流
    }
    frame.index = index_++;
    // 摄像头：真实时钟；视频文件：按标称帧率推进（回放确定、可复现）
    frame.stampNs = live_ ? nowNs()
                          : static_cast<int64_t>(frame.index) *
                                static_cast<int64_t>(1e9 / fps_);
    return true;
}

std::unique_ptr<FrameSource> FrameSource::create(const VisionConfig& cfg, std::string& err) {
    std::string source = cfg.runtime.source;
    if (source.empty()) {
        if (cfg.camera.useFile) {
            source = cfg.camera.file;
        } else {
            source = std::to_string(cfg.camera.index);
        }
    }
    if (source == "synthetic") {
        if (cv::norm(cfg.camera.intrinsics.dist) > 0.0) {
            err = "合成源仅支持理想针孔模型；请将 camera.dist 设为 0，真实畸变使用实拍数据验证";
            return nullptr;
        }
        auto synthetic = std::make_unique<SyntheticFrameSource>(cfg);
        if (synthetic->size().empty()) {
            err = "合成源地图无法读取；请检查 --map 或 localizer.mapImage";
            return nullptr;
        }
        return synthetic;
    }
    auto video = std::make_unique<VideoFrameSource>(source, cfg.camera);
    if (video->size().width <= 0) {
        err = "视频源不可用: " + source;
        return nullptr;
    }
    return video;
}

}  // namespace vision
