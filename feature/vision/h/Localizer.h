#pragma once

#include <opencv2/core.hpp>
#include <opencv2/features2d.hpp>
#include <opencv2/objdetect/aruco_detector.hpp>

#include <memory>
#include <string>
#include <vector>

#include "Geometry.h"
#include "VisionConfig.h"

namespace vision {

struct LocalizationResult {
    Pose2D pose;
    CameraPose camera;
    double confidence = 0.0;
    int inliers = 0;
    int goodMatches = 0;
    double reprojRmsPx = 0.0;
    bool tracked = false;
    std::string backend;
};

/// 全局定位模块接口。成功时返回场地绝对位姿与确定率。
class ILocalizer {
public:
    virtual ~ILocalizer() = default;
    virtual bool configure(const VisionConfig& cfg, const CameraIntrinsics& cam, std::string& err) = 0;
    /// prior 为里程计/上一帧给出的粗略位姿，可为 nullptr。
    virtual bool process(const cv::Mat& gray, const Pose2D* prior, LocalizationResult& out,
                         int64_t stampNs = -1) = 0;
    virtual std::string name() const = 0;
    virtual void reset() {}
};

/// 主后端：地面印刷图案 -> 单应 -> 平面位姿分解。
/// 全局重定位（SIFT + FLANN + 多假设 RANSAC）与帧间跟踪（LK 光流）两级。
class FloorPatternLocalizer final : public ILocalizer {
public:
    bool configure(const VisionConfig& cfg, const CameraIntrinsics& cam, std::string& err) override;
    bool process(const cv::Mat& gray, const Pose2D* prior, LocalizationResult& out,
                 int64_t stampNs = -1) override;
    std::string name() const override { return "floor_pattern"; }
    void reset() override;

private:
    bool recoverGlobal(const cv::Mat& gray, const Pose2D* prior, LocalizationResult& out);
    bool trackFrame(const cv::Mat& gray, LocalizationResult& out);
    bool refineWithInliers(const cv::Mat& hypothesis, const std::vector<cv::Point2f>& mapPts,
                           const std::vector<cv::Point2f>& imgPts,
                           LocalizationResult& out, std::vector<cv::Point2f>& seedMap,
                           std::vector<cv::Point2f>& seedImage);
    bool acceptPose(const CameraPose& pose, double* heightErrorOut) const;

    LocalizerConfig cfg_;
    CameraIntrinsics cam_;
    GroundMapper mapper_;

    cv::Mat mapGray_;
    std::vector<cv::Point2f> keypointMapPx_;  ///< 地图像素坐标
    cv::Mat descriptors_;
    cv::Ptr<cv::SIFT> sift_;
    cv::Ptr<cv::FlannBasedMatcher> matcher_;

    int diagCounter_ = 0;
    int64_t lastGlobalAttemptNs_ = -1;
    int64_t lastGlobalSuccessNs_ = -1;
    bool forceGlobal_ = false;
    Pose2D lastPose_;
    bool hasLastPose_ = false;
    bool seeded_ = false;
    cv::Mat prevGray_;
    std::vector<cv::Point2f> trackMapPx_;
    std::vector<cv::Point2f> trackImgPx_;
};

/// 备用后端：场地平面上的 ArUco 标签（配置给出每个标签的地面位姿）。
class ArucoLocalizer final : public ILocalizer {
public:
    bool configure(const VisionConfig& cfg, const CameraIntrinsics& cam, std::string& err) override;
    bool process(const cv::Mat& gray, const Pose2D* prior, LocalizationResult& out,
                 int64_t stampNs = -1) override;
    std::string name() const override { return "aruco"; }
    void reset() override { lastRunNs_ = -1; }

private:
    struct TagPose {
        int id = 0;
        cv::Point2d center;
        double yawDeg = 0.0;
    };
    ArucoConfig cfg_;
    CameraIntrinsics cam_;
    std::vector<TagPose> tags_;
    cv::Ptr<cv::aruco::ArucoDetector> detector_;
    int64_t lastRunNs_ = -1;
    int periodMs_ = 0;
    bool configured_ = false;
};

std::unique_ptr<ILocalizer> makeLocalizer(const std::string& backend);

}  // namespace vision
