/**
 * Gazebo Transport 相机适配器：连续读取仿真相机并复用现有定位、检测和 JSON 输出流程。
 * 读取参数：gazebo.topic、gazebo.waitTimeoutMs 和 camera.width/height；通信分组来自 GZ_PARTITION。
 * 实现步骤：订阅 gz.msgs.Image → 校验尺寸/像素格式/step/数据长度/时间戳 → RGB 等转 BGR →
 *           用一张最新帧替换缓存 → read 取走当前最新帧并分配连续处理帧号。
 * 提供结果：独立拥有像素内存的 Frame；stampNs 使用消息仿真时间，真值字段保持无效。
 * 性能策略：回调不执行视觉计算，只缓存最新图；计算落后时跳过中间帧，防止积压旧画面。
 * 异常行为：订阅失败在工厂报错；非法消息或等帧超时在主线程抛异常并以非零码退出。
 * 暂停行为：没有新消息就等待，waitTimeoutMs=0 可无限等待；时间回退保留给流水线重置状态。
 * 并发边界：回调只捕获共享缓存，不捕获源对象 this；销毁订阅时仍在执行的回调也不会悬空。
 */
#include "GazeboFrameSource.h"

#include <gz/msgs/image.pb.h>
#include <gz/transport/Node.hh>
#include <opencv2/imgproc.hpp>

#include <chrono>
#include <condition_variable>
#include <functional>
#include <limits>
#include <mutex>
#include <stdexcept>

#include "Log.h"

namespace vision {
bool decodeGazeboImage(const gz::msgs::Image& message, cv::Size expected,
                       Frame& out, std::string& err) {
    out = {};
    err.clear();
    const auto fail = [&](const char* text) { err = text; return false; };
    if (expected.width <= 0 || expected.height <= 0 ||
        message.width() != static_cast<unsigned>(expected.width) ||
        message.height() != static_cast<unsigned>(expected.height))
        return fail("Gazebo 图像分辨率与 camera.width/height 不符，请同步相机内参");
    if (!message.has_header() || !message.header().has_stamp())
        return fail("Gazebo 相机消息缺少仿真时间戳");
    const auto& stamp = message.header().stamp();
    if (stamp.sec() < 0 || stamp.nsec() < 0 || stamp.nsec() >= 1000000000 ||
        stamp.sec() > (std::numeric_limits<int64_t>::max() - stamp.nsec()) / 1000000000LL)
        return fail("Gazebo 相机时间戳无效或溢出");

    int channels = 0, conversion = -1;
    switch (message.pixel_format_type()) {
        case gz::msgs::RGB_INT8: channels = 3; conversion = cv::COLOR_RGB2BGR; break;
        case gz::msgs::BGR_INT8: channels = 3; break;
        case gz::msgs::RGBA_INT8: channels = 4; conversion = cv::COLOR_RGBA2BGR; break;
        case gz::msgs::BGRA_INT8: channels = 4; conversion = cv::COLOR_BGRA2BGR; break;
        case gz::msgs::L_INT8: channels = 1; conversion = cv::COLOR_GRAY2BGR; break;
        default: return fail("不支持此 Gazebo 像素格式；需要 8 位 RGB/BGR/RGBA/BGRA/灰度相机");
    }
    // step 包括行末 padding，不能假设所有消息都以 width*channels 紧密排列。
    if (message.step() < static_cast<uint64_t>(message.width()) * channels ||
        static_cast<uint64_t>(message.step()) * message.height() > message.data().size())
        return fail("Gazebo 相机行跨度或图像数据长度无效");
    const cv::Mat pixels(expected, CV_MAKETYPE(CV_8U, channels),
                         const_cast<char*>(message.data().data()), message.step());
    if (conversion < 0) out.bgr = pixels.clone();
    else cv::cvtColor(pixels, out.bgr, conversion);
    // 转换/克隆确保消息销毁后，主线程仍可安全持有图像。
    out.stampNs = stamp.sec() * 1000000000LL + stamp.nsec();
    return true;
}

namespace {
struct LatestFrame {
    std::mutex mutex;
    std::condition_variable ready;
    Frame frame;
    uint64_t sequence = 0;
    std::string error;
};

class GazeboFrameSource final : public FrameSource {
public:
    explicit GazeboFrameSource(const VisionConfig& cfg)
        : expected_(cfg.camera.width, cfg.camera.height), cfg_(cfg.gazebo),
          latest_(std::make_shared<LatestFrame>()) {
        const auto cache = latest_;
        const auto expected = expected_;
        std::function<void(const gz::msgs::Image&)> callback = [cache, expected](const auto& message) {
            Frame frame;
            std::string error;
            try {
                decodeGazeboImage(message, expected, frame, error);
            } catch (const std::exception& failure) {
                error = failure.what();
            }
            std::lock_guard<std::mutex> lock(cache->mutex);
            if (!error.empty()) cache->error = error;
            else {
                cache->frame = std::move(frame);
                ++cache->sequence;
            }
            cache->ready.notify_one();
        };
        if (!node_.Subscribe(cfg_.topic, callback))
            throw std::runtime_error("无法订阅 Gazebo 相机话题：" + cfg_.topic);
        VLOG_INFO("source", "订阅 %s；等待图像，确认 Gazebo 已播放且 GZ_PARTITION 相同", cfg_.topic.c_str());
    }
    ~GazeboFrameSource() override { node_.Unsubscribe(cfg_.topic); }

    bool read(Frame& frame) override {
        std::unique_lock<std::mutex> lock(latest_->mutex);
        const auto available = [&] { return latest_->sequence != consumed_ || !latest_->error.empty(); };
        if (cfg_.waitTimeoutMs == 0) latest_->ready.wait(lock, available);
        else if (!latest_->ready.wait_for(lock, std::chrono::milliseconds(cfg_.waitTimeoutMs), available))
            throw std::runtime_error("等待 Gazebo 相机超时：" + cfg_.topic +
                "；检查播放状态/通信分组，可将 gazebo.waitTimeoutMs=0 允许无限等待");
        if (!latest_->error.empty()) throw std::runtime_error(latest_->error);
        frame = latest_->frame;
        frame.index = index_++;
        consumed_ = latest_->sequence;
        return true;
    }
    cv::Size size() const override { return expected_; }
    std::string describe() const override { return "gazebo:" + cfg_.topic; }

private:
    cv::Size expected_;
    GazeboConfig cfg_;
    std::shared_ptr<LatestFrame> latest_;
    gz::transport::Node node_;
    uint64_t consumed_ = 0;
    int index_ = 0;
};
}  // namespace

std::unique_ptr<FrameSource> makeGazeboFrameSource(const VisionConfig& cfg, std::string& err) {
    try {
        return std::make_unique<GazeboFrameSource>(cfg);
    } catch (const std::exception& failure) {
        err = failure.what();
        return nullptr;
    }
}
}  // namespace vision
