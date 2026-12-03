/**
 * 定位后端接口、结果和跨帧状态声明。
 * 【职责与使用流程】
 *   1. configure 输入 VisionConfig 与处理图像对应的内参；process 输入灰度图、可空 prior 和时间戳。
 *   2. FloorPatternLocalizer 缓存地图特征，用全局 SIFT 匹配校准，再以 LK 跟踪短时传播对应关系。
 *   3. ArucoLocalizer 使用已知标签布局进行 PnP；reset 清理时间及跟踪状态，保留已配置资源。
 *   4. LocalizationResult 输出场地位姿、R/t、质量分和残差；tracked 区分跟踪与全局结果。
 *   5. process 返回 false 表示本帧无有效结果，也可能因标签周期未到而跳过；confidence 非概率。
 * 【接口与实现】
 *   本文件声明共享类型和接口；具体算法见同名 cpp（Log 为头文件内实现）。
 */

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
    double confidence = 0.0;     ///< 内点/残差/高度组成的质量分，非统计概率
    int inliers = 0;             ///< 图案后端是一致点数；ArUco 后端是参与标签数
    int goodMatches = 0;         ///< 几何验证前的有效点对数；标签后端同上
    double reprojRmsPx = 0.0;    ///< 当前解的图像重投影均方根误差（像素）
    bool tracked = false;       ///< true 来自光流，false 来自全局匹配或标签 PnP
    std::string backend;
};

/// 全局定位模块接口。成功时返回场地绝对位姿与质量评分。
class ILocalizer {
public:
    virtual ~ILocalizer() = default;
    virtual bool configure(const VisionConfig& cfg, const CameraIntrinsics& cam, std::string& err) = 0;
    /// prior 为上一帧/外部提供的粗略位姿，可为 nullptr；当前流水线使用上一帧结果。
    /// stampNs>=0 时按输入时间调度；缺省 -1 改用处理时钟；out 在每次调用时清空。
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
    int64_t lastGlobalAttemptNs_ = -1;  ///< 控制全局周期，失败尝试也会更新
    int64_t lastGlobalSuccessNs_ = -1;  ///< 控制跟踪最长有效期，只在全局成功时更新
    bool forceGlobal_ = false;
    Pose2D lastPose_;
    bool hasLastPose_ = false;
    bool seeded_ = false;
    cv::Mat prevGray_;
    std::vector<cv::Point2f> trackMapPx_;  ///< 不随光流移动的地图参照点
    std::vector<cv::Point2f> trackImgPx_;  ///< 与参照点逐项配对的上一帧像素点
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
