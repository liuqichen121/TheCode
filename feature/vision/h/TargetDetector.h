#pragma once

#include <opencv2/core.hpp>
#include <opencv2/features2d.hpp>

#include <memory>
#include <string>
#include <vector>

#include "VisionConfig.h"

namespace vision {

struct TargetDetection {
    cv::Rect2f box;
    cv::Point2f center;
    float confidence = 0.0f;
    std::string label;
    int inliers = 0;
};

/// 目标识别模块接口。
class ITargetDetector {
public:
    virtual ~ITargetDetector() = default;
    virtual bool configure(const VisionConfig& cfg, std::string& err) = 0;
    virtual bool detect(const cv::Mat& bgr, std::vector<TargetDetection>& out) = 0;
    virtual std::string name() const = 0;
};

/// 颜色块检测：地图/玩偶样式未定时可先跑通链路。
class ColorTargetDetector final : public ITargetDetector {
public:
    bool configure(const VisionConfig& cfg, std::string& err) override;
    bool detect(const cv::Mat& bgr, std::vector<TargetDetection>& out) override;
    std::string name() const override { return "color"; }

private:
    DetectorConfig cfg_;
    std::vector<HsvRange> ranges_;
    cv::Mat kernel_;
};

/// 模板匹配检测：给定玩偶模板图，SIFT + 比率测试 + 单应性定位。
class TemplateTargetDetector final : public ITargetDetector {
public:
    bool configure(const VisionConfig& cfg, std::string& err) override;
    bool detect(const cv::Mat& bgr, std::vector<TargetDetection>& out) override;
    std::string name() const override { return "template"; }

private:
    DetectorConfig cfg_;
    cv::Mat templateBgr_;
    cv::Mat templateGray_;
    std::vector<cv::KeyPoint> templateKp_;
    cv::Mat templateDesc_;
    cv::Ptr<cv::SIFT> sift_;
    cv::Ptr<cv::FlannBasedMatcher> matcher_;
};

/// 空检测器：目标样式完全未定时占位，保证链路可运行。
class NullDetector final : public ITargetDetector {
public:
    bool configure(const VisionConfig&, std::string&) override { return true; }
    bool detect(const cv::Mat&, std::vector<TargetDetection>& out) override {
        out.clear();
        return true;
    }
    std::string name() const override { return "none"; }
};

std::unique_ptr<ITargetDetector> makeDetector(const std::string& backend);

}  // namespace vision
