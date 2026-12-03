/**
 * 统一帧数据与输入源接口。
 * 【职责与使用流程】
 *   1. Frame 保存图像、从零开始的帧号、纳秒时间和可选合成真值。
 *   2. create 使用 camera/runtime 决定来源；read 提供下一帧，size/describe 提供实际尺寸与来源说明。
 *   3. read 返回 false 表示结束或失败，调用者结束取帧循环；本接口不区分这两种情况。
 *   4. groundTruth 仅用于合成评估，不可作为真实算法先验；时间戳不是 UTC 时间。
 * 【接口与实现】
 *   本文件声明共享类型和接口；具体算法见同名 cpp（Log 为头文件内实现）。
 */

#pragma once

#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>

#include <cstdint>
#include <memory>
#include <string>

#include "VisionConfig.h"

namespace vision {

struct Frame {
    cv::Mat bgr;            ///< 图像数据；一般为 BGR，流水线也支持 8 位灰度/BGRA
    int index = 0;         ///< 当前来源中从零开始的帧序号
    int64_t stampNs = 0;   ///< 来源自身时间轴（纳秒），0 是合法首帧时间
    Pose2D groundTruth;  ///< 仅合成源提供
};

/// 取帧抽象：摄像头 / 视频文件 / 合成场景 / 可选 Gazebo 相机。
class FrameSource {
public:
    virtual ~FrameSource() = default;
    /// 成功后填写 frame；false 包含输入结束/断流/渲染失败。
    /// Gazebo 源在等待超时或收到错误格式时抛异常，避免主程序误报正常完成。
    virtual bool read(Frame& frame) = 0;
    virtual cv::Size size() const = 0;
    virtual std::string describe() const = 0;

    static std::unique_ptr<FrameSource> create(const VisionConfig& cfg, std::string& err);
};

/// 摄像头或视频文件。
class VideoFrameSource final : public FrameSource {
public:
    VideoFrameSource(const std::string& target, const CameraConfig& camera);
    bool read(Frame& frame) override;
    cv::Size size() const override { return size_; }
    std::string describe() const override { return "video:" + target_; }

private:
    std::string target_;
    cv::VideoCapture cap_;
    cv::Size size_;
    int index_ = 0;
    double fps_ = 30.0;
    bool live_ = false;
};

}  // namespace vision
