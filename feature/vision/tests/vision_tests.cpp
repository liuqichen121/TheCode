/**
 * 无需摄像头的 C++ 回归测试入口：检查几何、配置、合成、账本及流水线契约。
 * 【输入参数】
 *   命令行第一个参数可选 geometry/config/synthetic/ledger/pipeline/localization/all，
 *   默认 all；测试内部创建配置、图像、临时地图与内存输出端，不依赖正式相机。
 * 【实现步骤】
 *   1. geometry 用独立构造的相机与 OpenCV 投影验证 yaw、旋转、单应正负号和反投影。
 *   2. config 检查默认值、字段读取、错误类型、缺失成组内参和非法范围。
 *   3. synthetic 检查目标投影、局部随机数可复现、长路线边界与近距离稳定性。
 *   4. ledger 检查同帧两个邻近目标不能互相合并、跨帧关联保持独立 ID。
 *   5. pipeline 检查无定位有效性消息、零时间戳节流、时间倒退重置及标准去畸变。
 *   6. localization 检查全局/跟踪调度、过期重定位、错误先验回退及遮挡失效。
 * 【提供结果】
 *   require/near 失败时抛出带说明的异常；main 打印 PASS 返回 0，失败打印原因返回 1。
 *   CMake 将六组分别注册到 CTest，另用 vision_node --selftest 注册端到端自测。
 * 【范围说明】
 *   临时文件由对象析构清理；此处验证确定性行为和回归风险，不衡量真实场景泛化能力。
 */

#include <opencv2/calib3d.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "Geometry.h"
#include "Pipeline.h"
#include "SyntheticScene.h"
#include "VisionConfig.h"

namespace {
using namespace vision;

// 轻量断言：任何失败立即终止当前测试组，由 main 输出原因并返回失败状态给 CTest。
void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

void near(double value, double expected, double tolerance, const std::string& message) {
    require(std::isfinite(value) && std::abs(value - expected) <= tolerance,
            message + ": actual=" + std::to_string(value) + ", expected=" + std::to_string(expected));
}

struct TemporaryFile {
    std::string path = cv::tempfile(".json");
    ~TemporaryFile() { std::error_code ignored; std::filesystem::remove(path, ignored); }
    void write(const std::string& contents) {
        std::ofstream file(path);
        file << contents;
    }
};

// 独立的解析参考矩阵，不调用合成器的相机构造函数。
// 三行分别来自相机的右、下、前方向在世界系中的分量。
CameraPose referenceCamera(double yaw, double pitch, double roll = 0.0) {
    const double c = std::cos(yaw), s = std::sin(yaw);
    const double cp = std::cos(pitch), sp = std::sin(pitch);
    const cv::Matx33d base(s, -c, 0, -sp * c, -sp * s, -cp, cp * c, cp * s, -sp);
    const cv::Matx33d imageRoll(std::cos(roll), -std::sin(roll), 0,
                                std::sin(roll), std::cos(roll), 0, 0, 0, 1);
    CameraPose camera;
    camera.R = imageRoll * base;
    camera.t = -(camera.R * cv::Vec3d(0.4, 0.4, 0.5));
    camera.valid = true;
    return camera;
}

cv::Point2d referenceProjection(const cv::Point3d& point, const CameraPose& camera,
                               const CameraIntrinsics& intr) {
    cv::Mat rotation;
    cv::Rodrigues(camera.R, rotation);
    std::vector<cv::Point2d> image;
    cv::projectPoints(std::vector<cv::Point3d>{point}, rotation, camera.t, intr.K(),
                       intr.distCoeffs(), image);
    return image.front();
}

// 通过独立解析相机和 OpenCV 投影验证，而非让被测合成器同时产生期望值和实际值。
void geometryTests() {
    const auto intr = estimateIntrinsics(640, 480, 100);
    const GroundMapper mapper{0.002, 2.4};
    for (double degrees : {0.0, 45.0, 90.0, 180.0, -90.0}) {
        for (double pitch : {20.0, 50.0}) {
            const auto camera = referenceCamera(deg2rad(degrees), deg2rad(pitch), deg2rad(13));
            const auto pose = pose2DFromCamera(camera);
            require(pose.valid, "参考相机必须有有效平面朝向");
            near(wrapPi(pose.yaw - deg2rad(degrees)), 0, 1e-10, "航向应取 R 的第三行");
            near(pose.x, 0.4, 1e-10, "相机世界位置 x");
            near(pose.y, 0.4, 1e-10, "相机世界位置 y");
            const auto& r = camera.R;
            const auto& t = camera.t;
            const cv::Matx33d plane(r(0, 0), r(0, 1), t[0], r(1, 0), r(1, 1), t[1],
                                     r(2, 0), r(2, 1), t[2]);
            const auto H = intr.K() * plane * mapper.planeMatrix();
            for (double sign : {-1.0, 1.0}) {
                CameraPose recovered;
                require(poseFromPlaneHomography(H * sign, intr, mapper, recovered),
                        "单应正负号不应改变真实解");
                near(cv::norm(cameraCenter(recovered) - cv::Vec3d(0.4, 0.4, 0.5)),
                     0, 1e-8, "单应恢复光心");
                near(cv::norm(cv::Mat(recovered.R - camera.R)), 0, 1e-8, "单应恢复旋转");
                near(cv::determinant(recovered.R), 1, 1e-8, "旋转必须为右手系");
            }
        }
    }
    const auto camera = referenceCamera(deg2rad(90), deg2rad(35));
    auto distorted = intr;
    distorted.dist = {0.12, -0.03, 0.002, -0.001, 0};
    const cv::Point3d target(1.2, 1.4, 0.06);
    const auto pixel = referenceProjection(target, camera, distorted);
    cv::Point2d ground;
    require(backProjectToPlane(pixel, camera, distorted, 0.06, ground), "畸变点反投影");
    near(cv::norm(ground - cv::Point2d(target.x, target.y)), 0, 1e-5, "去畸变后坐标回环");
    require(!backProjectToPlane(pixel, CameraPose{}, intr, 0, ground), "无效位姿不能反投影");
    const auto vertical = referenceCamera(0, deg2rad(90));
    require(!pose2DFromCamera(vertical).valid, "垂直光轴不能定义平面航向");
}

// 同时覆盖正常读取与拒绝错误输入，防止以后把配置错误误当成缺省值。
void configTests() {
    auto cfg = defaultVisionConfig();
    std::string error;
    require(validateVisionConfig(cfg, error), error);
    cfg.synthetic.pitchDeg = 90;
    require(!validateVisionConfig(cfg, error), "不允许垂直光轴");
    cfg = defaultVisionConfig();
    cfg.localizer.backend = "typo";
    require(!validateVisionConfig(cfg, error), "拼错后端必须报告错误");
    TemporaryFile json;
    json.write(R"({"synthetic":{"noiseSigma":8,"targetBgr":[1,2,3]},"runtime":{"dumpEveryN":1},"gazebo":{"topic":"/test/camera","waitTimeoutMs":17}})");
    std::string warning;
    cfg = loadVisionConfig(json.path, warning);
    near(cfg.synthetic.noiseSigma, 8, 0, "读取合成参数");
    near(cfg.synthetic.targetBgr[2], 3, 0, "读取 BGR");
    require(cfg.runtime.dumpEveryN == 1, "读取保存间隔");
    require(cfg.gazebo.topic == "/test/camera" && cfg.gazebo.waitTimeoutMs == 17, "读取 Gazebo 输入配置");
    cfg.gazebo.waitTimeoutMs = -1;
    require(!validateVisionConfig(cfg, error), "等帧超时不能是负数");
    json.write(R"({"detector":{"backend":"yolo","model":"m.onnx","classesFile":"c.names","inputSize":320,"confidenceThreshold":0.4,"nmsThreshold":0.5}})");
    cfg = loadVisionConfig(json.path, warning);
    require(validateVisionConfig(cfg, error), error);
    require(cfg.detector.inputSize == 320 && cfg.detector.model == "m.onnx", "YOLO配置读取");
    cfg.detector.inputSize = 319;
    require(!validateVisionConfig(cfg, error), "YOLO输入必须为32倍数");
    cfg.detector.inputSize = 320; cfg.detector.classesFile.clear();
    require(!validateVisionConfig(cfg, error), "YOLO类别文件路径必填");
    for (const auto& bad : {
        R"({"synthetic":{"noiseSigma":"wrong"}})",
        R"({"camera":{"width":1.5}})",
        R"({"camera":{"fx":500}})",
        R"({"synthetic":{"targetBgr":[1,2]}})"}) {
        json.write(bad);
        bool rejected = false;
        try { loadVisionConfig(json.path, warning); }
        catch (const std::exception&) { rejected = true; }
        require(rejected, "错误字段类型/不完整内参必须拒绝");
    }
}

// 分离无干扰投影检查与带干扰可复现检查，使失败能定位到几何或随机状态。
void syntheticTests() {
    SyntheticScene scene;
    require(scene.buildFromImage(cv::Mat(120, 160, CV_8UC3, cv::Scalar(100, 100, 100))),
            "加载测试背景");
    auto cfg = defaultVisionConfig();
    cfg.camera.width = 640;
    cfg.camera.height = 480;
    cfg.camera.intrinsics = estimateIntrinsics(640, 480, 100);
    cfg.synthetic.occluders = 0;
    cfg.synthetic.blurSigma = cfg.synthetic.noiseSigma = cfg.synthetic.lightGradient = 0;
    const auto pose = scriptedPose(0, cfg.synthetic, 3.2, 2.4);
    const auto camera = referenceCamera(deg2rad(90), deg2rad(35));
    cv::Mat image, gray;
    auto options = syntheticOptions(cfg, 0);
    require(scene.render(pose, cfg.camera.intrinsics, {640, 480}, options, image, gray),
            "生成测试画面");
    cv::Mat red;
    cv::inRange(image, options.targetBgr, options.targetBgr, red);
    const auto moments = cv::moments(red, true);
    require(moments.m00 > 0, "场内目标应该可见");
    const auto expected = referenceProjection({1.2, 1.4, 0.06}, camera, cfg.camera.intrinsics);
    near(moments.m10 / moments.m00, expected.x, 1.0, "渲染目标 x 与独立针孔投影一致");
    near(moments.m01 / moments.m00, expected.y, 1.0, "渲染目标 y 与独立针孔投影一致");
    options.noiseSigma = 8;
    options.occluders = 2;
    cv::Mat first, second;
    require(scene.render(pose, cfg.camera.intrinsics, {640, 480}, options, first, gray), "噪声渲染");
    cv::Mat unrelated(30, 30, CV_32F);
    cv::randn(unrelated, 0, 1);  // 故意扰动 OpenCV 全局随机状态。
    require(scene.render(pose, cfg.camera.intrinsics, {640, 480}, options, second, gray), "重复渲染");
    require(cv::norm(first, second, cv::NORM_INF) == 0, "同种子画面必须逐像素一致");
    for (int secondIndex = 0; secondIndex < 1000; ++secondIndex) {
        const auto p = scriptedPose(secondIndex, cfg.synthetic, 3.2, 2.4);
        require(p.valid && p.x >= 0.4 - 1e-9 && p.x <= 2.8 + 1e-9 &&
                p.y >= 0.4 - 1e-9 && p.y <= 2.0 + 1e-9, "长时间路线不应越界");
    }
    options.targetGround = {pose.x, pose.y};
    require(scene.render(pose, cfg.camera.intrinsics, {640, 480}, options, image, gray),
            "目标水平距离为零不能产生除零/整数溢出");
}

// 内存接收端代替网络/文件，检查流水线发出的实际消息，不依赖外部接收程序。
class MemorySink final : public IResultSink {
public:
    bool open(std::string&) override { return true; }
    void publish(const std::string& line) override { lines.push_back(line); }
    std::string describe() const override { return "test"; }
    std::vector<std::string> lines;
};

// 两个相距小于合并半径的目标仍应在同一帧获得不同 ID，随后各自累计一票。
void ledgerTests() {
    const auto camera = referenceCamera(deg2rad(90), deg2rad(35));
    const auto intr = estimateIntrinsics(640, 480, 100);
    ObjectLedger ledger(LedgerConfig{});
    std::vector<TargetDetection> detections;
    for (double x : {1.0, 1.05}) {
        TargetDetection d;
        d.center = referenceProjection({x, 1.3, 0.06}, camera, intr);
        d.label = "doll";
        d.confidence = 0.9f;
        detections.push_back(d);
    }
    std::vector<TrackedObject> touched;
    ledger.update(detections, camera, intr, 0, touched);
    require(ledger.objects().size() == 2, "同帧两个相邻目标不能合成一票");
    ledger.update(detections, camera, intr, 33000000, touched);
    require(touched.size() == 2 && touched[0].id != touched[1].id &&
            touched[0].hits == 2 && touched[1].hits == 2, "跨帧关联必须一对一");
}

// 测试有效性和调度边界：第一帧时间 0、周期内帧、倒退时间，以及非零镜头畸变。
void pipelineTests() {
    auto cfg = defaultVisionConfig();
    cfg.localizer.backend = cfg.detector.backend = "none";
    Pipeline pipeline;
    std::string error;
    require(pipeline.init(cfg, error), error);
    MemorySink sink;
    pipeline.setMapSink(&sink);
    Frame frame;
    frame.bgr = cv::Mat(cfg.camera.height, cfg.camera.width, CV_8UC3, cv::Scalar(100, 100, 100));
    PipelineOutput output;
    pipeline.processFrame(frame, output);
    require(sink.lines.size() == 1, "没有定位也要发送每帧有效性");
    cv::FileStorage json(sink.lines.back(), cv::FileStorage::READ | cv::FileStorage::MEMORY |
                                            cv::FileStorage::FORMAT_JSON);
    require(static_cast<int>(json["valid"]) == 0 && !output.hasPose,
            "不能把过期位置当作当前有效位姿");
    cfg.detector.backend = "color";
    cfg.detector.periodMs = 100;
    require(pipeline.init(cfg, error), error);
    frame.bgr.setTo(cv::Scalar(40, 60, 200));
    pipeline.processFrame(frame, output);
    const double firstDetectMs = output.detectMs;
    frame.index = 1;
    frame.stampNs = 1000000;
    pipeline.processFrame(frame, output);
    require(firstDetectMs > 0.0 && output.detectMs == 0.0,
            "时间戳 0 是合法第一帧，不能绕过检测节流");
    frame.stampNs = 0;
    pipeline.processFrame(frame, output);
    require(output.detectMs > 0.0, "时间倒退必须重置调度");
    cfg.detector.backend = "none";
    cfg.camera.intrinsics.dist = {0.2, -0.02, 0.001, 0.002, 0};
    require(pipeline.init(cfg, error), error);
    cv::rectangle(frame.bgr, {100, 100, 180, 180}, cv::Scalar(0, 255, 0), -1);
    frame.stampNs = 0;
    pipeline.processFrame(frame, output);
    cv::Mat independentlyRectified;
    cv::undistort(frame.bgr, independentlyRectified, cfg.camera.intrinsics.K(),
                  cfg.camera.intrinsics.distCoeffs(), cfg.camera.intrinsics.K());
    near(cv::norm(output.image, independentlyRectified, cv::NORM_INF), 0, 1.0,
         "流水线输出应与标准去畸变一致，标注和识别使用同一图像");
    require(cv::norm(output.image, frame.bgr, cv::NORM_INF) > 0, "畸变配置确实生效");
}

// 使用显式给定的帧时间验证调度，避免测试结果受机器运行快慢影响。
void localizationTests() {
    auto cfg = defaultVisionConfig();
    cfg.camera.width = 640;
    cfg.camera.height = 480;
    cfg.camera.intrinsics = estimateIntrinsics(640, 480, 100);
    cfg.synthetic.occluders = 0;
    cfg.synthetic.noiseSigma = 0;
    cfg.detector.backend = "none";
    SyntheticScene scene;
    require(scene.build(7, {1600, 1200}), "生成定位背景");
    TemporaryFile map;
    map.path += ".png";
    require(cv::imwrite(map.path, scene.texture()), "保存定位地图");
    cfg.localizer.mapImage = map.path;
    Frame frame;
    frame.groundTruth = scriptedPose(0, cfg.synthetic, 3.2, 2.4);
    cv::Mat gray;
    require(scene.render(frame.groundTruth, cfg.camera.intrinsics, {640, 480},
                          syntheticOptions(cfg, 0), frame.bgr, gray), "渲染定位图像");
    FloorPatternLocalizer localizer;
    std::string error;
    require(localizer.configure(cfg, cfg.camera.intrinsics, error), error);
    LocalizationResult result;
    require(localizer.process(gray, nullptr, result, 0) && !result.tracked,
            "第一帧必须全局定位");
    require(localizer.process(gray, nullptr, result, 100000000) && result.tracked,
            "100 ms 应逐帧跟踪，不受程序运行速度影响");
    require(result.reprojRmsPx >= 0 && std::isfinite(result.reprojRmsPx), "跟踪 RMS 必须可计算");
    require(localizer.process(gray, nullptr, result, 201000000) && !result.tracked,
            "201 ms 应按输入时间触发全局校准");
    localizer.reset();
    require(localizer.process(gray, nullptr, result, 0) && !result.tracked,
            "reset 必须同时清理计时和跟踪状态");
    cfg.localizer.maxTrackAgeMs = 50;
    require(localizer.configure(cfg, cfg.camera.intrinsics, error), error);
    require(localizer.process(gray, nullptr, result, 0), "过期测试先获得全局位姿");
    require(localizer.process(gray, nullptr, result, 100000000) && !result.tracked,
            "超过跟踪有效期必须重新全局定位，不能继续输出漂移位姿");
    cfg.localizer.searchRadiusM = 0.01;
    require(localizer.configure(cfg, cfg.camera.intrinsics, error), error);
    const Pose2D wrongPrior{3.1, 2.3, 0, true};
    require(localizer.process(gray, &wrongPrior, result, 0), "错误局部先验应回退全图搜索");
    require(std::hypot(result.pose.x - frame.groundTruth.x,
                        result.pose.y - frame.groundTruth.y) < 0.03, "回退后应找回真实位置");
    cv::Mat blank(gray.size(), gray.type(), cv::Scalar(0));
    require(!localizer.process(blank, nullptr, result, 1000000000) && !result.pose.valid,
            "完全遮挡必须失效，不能沿用成功结果");
    cfg.localizer.queryScale = 0.5;
    cfg.localizer.searchRadiusM = -1;
    cfg.localizer.maxTrackAgeMs = 1000;
    require(localizer.configure(cfg, cfg.camera.intrinsics, error), error);
    require(localizer.process(gray, nullptr, result, 0), "缩小查询图仍应完成全局定位");
    require(std::hypot(result.pose.x - frame.groundTruth.x,
                       result.pose.y - frame.groundTruth.y) < 0.03,
            "缩放关键点必须还原到原图，不能改变几何尺度");
    require(localizer.process(gray, nullptr, result, 100000000) && result.tracked,
            "缩小全局查询后，原分辨率光流仍应有效");
    cfg.localizer.mapGridSize = 8;
    cfg.localizer.siftContrastThreshold = 0.015;
    require(localizer.configure(cfg, cfg.camera.intrinsics, error), error);
    require(localizer.process(gray, nullptr, result, 0), "地图均匀分区后仍应完成全局定位");
    require(std::hypot(result.pose.x - frame.groundTruth.x,
                       result.pose.y - frame.groundTruth.y) < 0.03,
            "地图分区不能破坏描述子与坐标的对应关系");
    cfg.localizer.mapFeatureScale = 2.0;
    require(localizer.configure(cfg, cfg.camera.intrinsics, error), error);
    require(localizer.process(gray, nullptr, result, 0), "放大参考地图后应能恢复全局位姿");
    require(std::hypot(result.pose.x - frame.groundTruth.x,
                       result.pose.y - frame.groundTruth.y) < 0.03,
            "地图特征放大后坐标必须还原，米制尺度不能翻倍");
    cfg.localizer.fieldHeightM = 3.2;
    require(!localizer.configure(cfg, cfg.camera.intrinsics, error), "不等比例地图不得静默定位");
}

}  // namespace

// 一个进程可运行单组或全部组；正常退出码 0 让 CTest 判断通过，异常返回 1。
int main(int argc, char** argv) {
    try {
        const std::string group = argc > 1 ? argv[1] : "all";
        if (group == "geometry" || group == "all") geometryTests();
        if (group == "config" || group == "all") configTests();
        if (group == "synthetic" || group == "all") syntheticTests();
        if (group == "ledger" || group == "all") ledgerTests();
        if (group == "pipeline" || group == "all") pipelineTests();
        if (group == "localization" || group == "all") localizationTests();
        std::cout << group << " PASS\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
