#pragma once

#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>

#include <cstdint>
#include <memory>
#include <string>

#include "VisionConfig.h"

namespace vision {

struct Frame {
    cv::Mat bgr;
    int index = 0;
    int64_t stampNs = 0;
    Pose2D groundTruth;  ///< 仅合成源提供
};

/// 取帧抽象：摄像头 / 视频文件 / 合成场景。
class FrameSource {
public:
    virtual ~FrameSource() = default;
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
