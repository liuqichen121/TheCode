#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "FrameSource.h"
#include "Geometry.h"
#include "Localizer.h"
#include "ResultPublisher.h"
#include "TargetDetector.h"
#include "VisionConfig.h"

namespace vision {

/// 跨帧目标账本：把检测框反投影到场地坐标，按距离合并并投票。
struct TrackedObject {
    int id = 0;
    cv::Point2d ground;
    std::string label;
    double confidence = 0.0;
    int hits = 0;
    int misses = 0;
    int64_t lastSeenNs = 0;
};

class ObjectLedger {
public:
    explicit ObjectLedger(LedgerConfig cfg) : cfg_(std::move(cfg)) {}
    /// 用当前相机位姿把检测结果投到地面并合并；命中返回更新后的对象列表。
    void update(const std::vector<TargetDetection>& dets,
                const CameraPose& cam,
                const CameraIntrinsics& intr,
                int64_t stampNs,
                std::vector<TrackedObject>& touched);
    const std::vector<TrackedObject>& objects() const { return objects_; }
    void clear() { objects_.clear(); nextId_ = 1; }

private:
    LedgerConfig cfg_;
    std::vector<TrackedObject> objects_;
    int nextId_ = 1;
};

struct PipelineOutput {
    cv::Mat image;  ///< 实际处理的去畸变图像，标注框使用此像素坐标系
    bool hasPose = false;
    LocalizationResult pose;
    std::vector<TargetDetection> detections;
    std::vector<TrackedObject> touchedObjects;
    double localizeMs = 0.0;
    double detectMs = 0.0;
};

/// 主控流水线：取帧 -> 定位 -> 识别 -> 投影合并 -> 发放。
class Pipeline {
public:
    bool init(const VisionConfig& cfg, std::string& err);
    /// 处理一帧并发放结果；返回 false 表示该帧被节流跳过（不算错误）。
    bool processFrame(const Frame& frame, PipelineOutput& out);
    void setMapSink(IResultSink* sink) { sink_ = sink; }
    const VisionConfig& config() const { return cfg_; }
    const std::string& localizerName() const { return localizerName_; }
    const std::string& detectorName() const { return detectorName_; }

private:
    VisionConfig cfg_;
    std::unique_ptr<ILocalizer> localizer_;
    std::unique_ptr<ITargetDetector> detector_;
    std::unique_ptr<ObjectLedger> ledger_;
    IResultSink* sink_ = nullptr;
    std::string localizerName_;
    std::string detectorName_;

    int64_t lastDetectNs_ = -1;
    int64_t lastFrameNs_ = -1;
    Pose2D lastPose_;
    CameraIntrinsics processingIntrinsics_;
    bool rectify_ = false;
    cv::Mat undistortMap1_, undistortMap2_;

    void publishPose(const Frame& frame, const LocalizationResult& res, double latencyMs);
    void publishInvalidPose(const Frame& frame);
    void publishDetection(const Frame& frame, const TargetDetection& det, const Pose2D* pose);
    void publishObject(const Frame& frame, const TrackedObject& obj);
};

}  // namespace vision
