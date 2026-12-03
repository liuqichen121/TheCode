/**
 * 统一图像来源：让主循环以相同的 Frame 接口读取相机、视频、合成与 Gazebo 画面。
 * 【输入参数】
 *   runtime.source 优先；未指定时由 camera.useFile/file 或 camera.index 决定。
 *   camera.width/height/fps 用于请求相机参数或设置合成输出；合成模式还读取
 *   localizer.mapImage、场地尺寸、相机高度、内参与 synthetic 场景/路线参数。
 * 【实现步骤】
 *   1. 工厂识别 synthetic、gazebo、纯整数相机索引或视频路径，并创建对应输入源。
 *   2. 相机/视频调用 VideoCapture 取帧；相机参数请求后记录设备实际尺寸。
 *   3. 合成源加载已准备好的地图，按帧号/fps 计算路线位姿，再渲染当前画面。
 *   4. 为每帧填写索引和纳秒时间戳，供定位、检测周期及跟踪有效期使用。
 *   5. Gazebo 分支交给 GazeboFrameSource 订阅图像，使用消息仿真时间和最新帧缓存。
 * 【提供结果】
 *   read 成功给出 BGR 图像、序号、时间戳；合成源另外附带 groundTruth 供评估。
 *   创建失败返回空指针并填写 err；视频结束、相机断流或渲染失败使 read 返回 false；
 *   Gazebo 格式错误/等帧超时抛异常，避免误报正常完成。
 * 【时间与限制】
 *   相机使用 steady_clock，视频/合成使用名义帧率，Gazebo 使用消息仿真时间，均不是 UTC。
 *   合成源不模拟镜头畸变；本模块不做识别，也不把 groundTruth 送进定位算法。
 */

#include "FrameSource.h"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/videoio.hpp>

#include <cctype>
#include <chrono>

#include "Log.h"
#include "SyntheticScene.h"
#ifdef VISION_WITH_GAZEBO
#include "GazeboFrameSource.h"
#endif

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

    // 合成帧按数据时间前进：即使程序计算速度变慢，相邻帧仍相隔 1/fps，便于重复测试。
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

// 数字字符串解释为摄像头编号，其余字符串交给 VideoCapture 作为文件/流地址。
// cap.set 是向设备请求参数，设备可能不接受，因此读取并记录实际尺寸供上层核对。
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

// 不对视频做播放等待；主循环可尽快读完文件，调度则使用名义帧率构造的时间戳。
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

// runtime.source 是最高优先级，留空才按 camera 配置选源；合成地图须由调用方先准备好。
std::unique_ptr<FrameSource> FrameSource::create(const VisionConfig& cfg, std::string& err) {
    std::string source = cfg.runtime.source;
    if (source.empty()) {
        if (cfg.camera.useFile) {
            source = cfg.camera.file;
        } else {
            source = std::to_string(cfg.camera.index);
        }
    }
    if (source == "gazebo") {
#ifdef VISION_WITH_GAZEBO
        return makeGazeboFrameSource(cfg, err);
#else
        err = "当前构建未开启 Gazebo；使用 gazebo/run_vision.sh 或 CMake -DVISION_WITH_GAZEBO=ON";
        return nullptr;
#endif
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
