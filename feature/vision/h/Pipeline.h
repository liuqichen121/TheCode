/**
 * 视觉总流程接口、单帧输出与目标账本数据结构。
 * 【职责与使用流程】
 *   1. init 接收完整配置，processFrame 输入 Frame，setMapSink 绑定外部管理生命周期的输出端。
 *   2. 流水线按预处理→定位→周期检测→目标平面投影→跨帧合并→消息发布组织调用。
 *   3. PipelineOutput 保留当前处理图像、当前有效位姿、检测及本次命中对象，供主程序标注/统计。
 *   4. ObjectLedger 使用固定高度平面和同类近邻匹配维护 ID；hits 达阈值后由流水线发布对象。
 *   5. 账本 miss 计数以有效定位时的检测更新为单位；本模块不执行车体控制或抓取。
 * 【接口与实现】
 *   本文件声明共享类型和接口；具体算法见同名 cpp（Log 为头文件内实现）。
 */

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
    int hits = 0;                ///< 对象累计命中更新数，作为位置平均权重和发布票数
    int misses = 0;              ///< 连续未命中的账本更新数，命中归零
    int64_t lastSeenNs = 0;      ///< 最后一次观测的帧时间戳（纳秒）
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

/// 主控流水线：接收已取出的帧 -> 预处理 -> 定位 -> 识别 -> 投影合并 -> 发放。
class Pipeline {
public:
    bool init(const VisionConfig& cfg, std::string& err);
    /// 必须先成功 init。返回 true 表示定位成功或检测调用成功（检测可为空）。
    /// false 也可能表示输入无效、无有效定位且检测未到期；定位有效性看 out.hasPose。
    bool processFrame(const Frame& frame, PipelineOutput& out);
    /// 借用指针，不接管所有权；输出端必须活到最后一次处理结束，可传 nullptr 关闭发布。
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
