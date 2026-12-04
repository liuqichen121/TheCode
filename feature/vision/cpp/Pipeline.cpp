/**
 * 逐帧视觉总流程与目标账本：连接图像预处理、定位、检测、坐标投影及发布。
 * 【输入参数】
 *   init 接收完整 VisionConfig，并分别初始化定位器、检测器和账本；
 *   processFrame 接收 Frame（图像/帧号/纳秒时间）；setMapSink 绑定外部拥有的输出端。
 *   账本读取 ledger 的目标高度、合并半径、最小票数与最大漏检更新次数。
 * 【实现步骤】
 *   1. 重置本帧输出；检查分辨率和图像类型，时间倒退则清除跨帧状态。
 *   2. 缓存去畸变映射，统一处理为 BGR；定位、检测和显示使用同一像素坐标系。
 *   3. 调用定位器；成功发布当前 pose，失败发布 valid=false 并清除外部旧先验。
 *   4. 按帧时间戳调度检测；二维目标在定位失败时仍可发布，但 pose_valid=false。
 *   5. 只有当前相机位姿有效时，才将检测中心投影到目标高度平面，
 *      按同类最近距离进行一对一贪心关联、均值融合与投票；达到票数才发布 object。
 * 【提供结果】
 *   PipelineOutput 含实际处理图像、当前位姿、检测框、本次命中对象及两个阶段耗时。
 *   输出端接收 pose/target/object JSON 行；pose.latency_ms 只统计定位调用耗时。
 * 【使用限制】
 *   miss 按账本 update 调用递增，非所有输入帧；账本尚无已抓取标记及全局最优关联。
 *   source 彻底断流时本模块收不到帧，下游还需按接收超时判断失联。
 */

#include "Pipeline.h"

#include <opencv2/imgproc.hpp>
#include <opencv2/calib3d.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "Log.h"

namespace vision {
namespace {
constexpr const char* kTag = "pipeline";

// 对外 yaw 转为度，位置保持米；只在当前定位成功时调用，避免把旧坐标标成有效。
std::string formatPoseLine(const Frame& frame, const LocalizationResult& res, double latencyMs) {
    std::string s = "{\"type\":\"pose\"";
    s += ",\"stamp_ns\":" + std::to_string(frame.stampNs);
    s += ",\"frame\":" + std::to_string(frame.index);
    s += ",\"valid\":true";
    s += ",\"x\":" + jsonNumber(res.pose.x, 4);
    s += ",\"y\":" + jsonNumber(res.pose.y, 4);
    s += ",\"yaw_deg\":" + jsonNumber(rad2deg(res.pose.yaw), 3);
    s += ",\"confidence\":" + jsonNumber(res.confidence, 3);
    s += ",\"inliers\":" + std::to_string(res.inliers);
    s += ",\"tracked\":" + jsonBool(res.tracked);
    s += ",\"backend\":" + jsonString(res.backend);
    s += ",\"latency_ms\":" + jsonNumber(latencyMs, 2);
    s += "}";
    return s;
}

}  // namespace

// ---------------------------------------------------------------------------
// ObjectLedger
// ---------------------------------------------------------------------------

// 本次调用是一次观测更新：即便 dets 为空也会增加漏检计数。
// 流水线仅在检测执行且本帧相机位姿有效时调用，因此 misses 不等于经过的相机帧数。
void ObjectLedger::update(const std::vector<TargetDetection>& dets,
                          const CameraPose& cam,
                          const CameraIntrinsics& intr,
                          int64_t stampNs,
                          std::vector<TrackedObject>& touched) {
    touched.clear();
    for (auto& obj : objects_) obj.misses += 1;
    // 每个历史对象在一帧中最多匹配一次，新建对象也不能被本帧第二个框认领。
    std::vector<bool> assigned(objects_.size(), false);

    for (const auto& det : dets) {
        cv::Point2d ground;
        if (!backProjectToPlane(det.center, cam, intr, cfg_.targetHeightM, ground)) continue;

        TrackedObject* best = nullptr;
        // 只在同类、尚未被本次检测占用的对象中选半径内最近者；这是贪心关联。
        double bestDist = cfg_.mergeRadiusM;
        size_t bestIndex = objects_.size();
        for (size_t i = 0; i < objects_.size(); ++i) {
            auto& obj = objects_[i];
            if (assigned[i] || obj.label != det.label) continue;
            const double d = std::hypot(obj.ground.x - ground.x, obj.ground.y - ground.y);
            if (d < bestDist) {
                bestDist = d;
                best = &obj;
                bestIndex = i;
            }
        }
        if (best == nullptr) {
            TrackedObject obj;
            obj.id = nextId_++;
            obj.ground = ground;
            obj.label = det.label;
            obj.confidence = det.confidence;
            obj.hits = 1;
            obj.misses = 0;
            obj.lastSeenNs = stampNs;
            objects_.push_back(obj);
            assigned.push_back(true);
            best = &objects_.back();
        } else {
            // 按累计 hits 做等权观测均值，confidence 保留历史最大值；不包含卡尔曼滤波或时间衰减。
            const double w = static_cast<double>(best->hits);
            best->ground.x = (best->ground.x * w + ground.x) / (w + 1.0);
            best->ground.y = (best->ground.y * w + ground.y) / (w + 1.0);
            best->confidence = std::max(best->confidence, static_cast<double>(det.confidence));
            best->hits += 1;
            best->misses = 0;
            best->lastSeenNs = stampNs;
            assigned[bestIndex] = true;
        }
        touched.push_back(*best);
    }

    objects_.erase(std::remove_if(objects_.begin(), objects_.end(),
                                  [this](const TrackedObject& o) {
                                      return o.misses > cfg_.maxMissFrames;
                                  }),
                   objects_.end());
}

// ---------------------------------------------------------------------------
// Pipeline
// ---------------------------------------------------------------------------

// 初始化时再校验一次，保证不经 main 而直接使用 Pipeline 的测试/调用者也受检查。
bool Pipeline::init(const VisionConfig& cfg, std::string& err) {
    if (!validateVisionConfig(cfg, err)) return false;
    cfg_ = cfg;
    lastPose_ = {};
    lastDetectNs_ = lastFrameNs_ = -1;
    undistortMap1_.release();
    undistortMap2_.release();
    processingIntrinsics_ = cfg.camera.intrinsics;
    rectify_ = cv::norm(processingIntrinsics_.dist) > 0.0;
    // 输入先按原始畸变去畸变，后端应看到零畸变内参，避免对同一像素重复校正。
    processingIntrinsics_.dist = {0, 0, 0, 0, 0};

    localizer_ = makeLocalizer(cfg_.localizer.backend);
    if (localizer_) {
        std::string sub;
        if (!localizer_->configure(cfg_, processingIntrinsics_, sub)) {
            if (cfg_.localizer.backend == "none") {
                localizer_.reset();
            } else {
                err = "定位模块初始化失败: " + sub;
                return false;
            }
        } else {
            localizerName_ = localizer_->name();
        }
    }
    if (!localizer_) localizerName_ = "none";

    detector_ = makeDetector(cfg_.detector.backend);
    std::string sub;
    if (!detector_->configure(cfg_, sub)) {
        err = "识别模块初始化失败: " + sub;
        return false;
    }
    detectorName_ = detector_->name();

    ledger_ = std::make_unique<ObjectLedger>(cfg_.ledger);
    VLOG_INFO(kTag, "ready: localizer=%s detector=%s", localizerName_.c_str(),
              detectorName_.c_str());
    return true;
}

// out 每帧重新创建，防止上一帧成功结果残留；调用前必须已成功 init。
// 返回值表示有定位成功或检测调用成功，不等同于“本帧有定位”或“识别到目标”。
bool Pipeline::processFrame(const Frame& frame, PipelineOutput& out) {
    out = PipelineOutput{};
    if (frame.bgr.empty()) {
        publishInvalidPose(frame);
        return false;
    }
    if (lastFrameNs_ >= 0 && frame.stampNs < lastFrameNs_) {
        if (localizer_) localizer_->reset();
        ledger_->clear();
        lastPose_ = {};
        lastDetectNs_ = -1;
    }
    lastFrameNs_ = frame.stampNs;
    // 内参必须对应运行分辨率；自动缩放不能修复未知裁剪带来的主点偏移。
    if (frame.bgr.cols != cfg_.camera.width || frame.bgr.rows != cfg_.camera.height) {
        VLOG_WARN(kTag, "输入分辨率与 camera.width/height 不一致，请更新对应内参");
        lastPose_ = {};
        publishInvalidPose(frame);
        return false;
    }
    out.image = frame.bgr;
    if (frame.bgr.depth() != CV_8U ||
        (frame.bgr.channels() != 1 && frame.bgr.channels() != 3 && frame.bgr.channels() != 4)) {
        lastPose_ = {};
        publishInvalidPose(frame);
        return false;
    }
    if (rectify_) {
        if (undistortMap1_.empty()) {
            cv::initUndistortRectifyMap(cfg_.camera.intrinsics.K(),
                cfg_.camera.intrinsics.distCoeffs(), cv::noArray(), processingIntrinsics_.K(),
                frame.bgr.size(), CV_16SC2, undistortMap1_, undistortMap2_);
        }
        // 另建输出矩阵，保护原始 Frame 图像；识别框与保存标注均引用去畸变后的坐标。
        cv::Mat rectified;
        cv::remap(frame.bgr, rectified, undistortMap1_, undistortMap2_, cv::INTER_LINEAR);
        out.image = rectified;
    }
    if (out.image.channels() == 1) cv::cvtColor(out.image, out.image, cv::COLOR_GRAY2BGR);
    if (out.image.channels() == 4) cv::cvtColor(out.image, out.image, cv::COLOR_BGRA2BGR);

    cv::Mat gray;
    if (out.image.channels() == 3) {
        cv::cvtColor(out.image, gray, cv::COLOR_BGR2GRAY);
    } else {
        gray = out.image;
    }

    bool didWork = false;

    // 定位：节流由定位器内部处理（跟踪每帧跑，全局重定位按周期）
    if (localizer_) {
        const int64_t t0 = cv::getTickCount();
        const Pose2D* prior = lastPose_.valid ? &lastPose_ : nullptr;
        LocalizationResult res;
        const bool ok = localizer_->process(gray, prior, res, frame.stampNs);
        out.localizeMs = 1000.0 * static_cast<double>(cv::getTickCount() - t0) /
                         cv::getTickFrequency();
        if (ok && res.pose.valid) {
            out.hasPose = true;
            out.pose = res;
            lastPose_ = res.pose;
            publishPose(frame, res, out.localizeMs);
            didWork = true;
        }
    }
    // 不沿用历史位置冒充当前测量；二维检测仍可以继续，但不能用无效位姿更新场地账本。
    if (!out.hasPose) {
        lastPose_ = {};
        publishInvalidPose(frame);
    }

    // 识别：按节流周期运行
    // 用数据时间而非计算耗时节流；-1 表示从未运行，合法的时间戳 0 不能兼作哨兵。
    const bool detectDue =
        cfg_.detector.periodMs <= 0 || lastDetectNs_ < 0 ||
        (frame.stampNs - lastDetectNs_) >= static_cast<int64_t>(cfg_.detector.periodMs) * 1000000LL;
    if (detectDue) {
        const int64_t t0 = cv::getTickCount();
        std::vector<TargetDetection> dets;
        if (detector_->detect(out.image, dets)) {
            out.detections = dets;
            for (const auto& d : dets) {
                publishDetection(frame, d, out.hasPose ? &out.pose.pose : nullptr);
            }
            if (cfg_.ledger.enabled) {
                const Pose2D* pose = out.hasPose ? &out.pose.pose : nullptr;
                if (pose != nullptr && out.pose.camera.valid) {
                    ledger_->update(dets, out.pose.camera, processingIntrinsics_,
                                    frame.stampNs, out.touchedObjects);
                    for (const auto& obj : out.touchedObjects) {
                        if (obj.hits >= cfg_.ledger.minVotes) publishObject(frame, obj);
                    }
                }
            }
            didWork = true;
        }
        out.detectMs = 1000.0 * static_cast<double>(cv::getTickCount() - t0) /
                       cv::getTickFrequency();
        lastDetectNs_ = frame.stampNs;
    }

    return didWork;
}

void Pipeline::publishPose(const Frame& frame, const LocalizationResult& res, double latencyMs) {
    if (sink_ == nullptr) return;
    sink_->publish(formatPoseLine(frame, res, latencyMs));
}

void Pipeline::publishInvalidPose(const Frame& frame) {
    if (!sink_) return;
    sink_->publish("{\"type\":\"pose\",\"stamp_ns\":" + std::to_string(frame.stampNs) +
        ",\"frame\":" + std::to_string(frame.index) + ",\"valid\":false,\"backend\":" +
        jsonString(localizerName_) + "}");
}

// 二维消息只给中心像素和位姿有效标志；场地坐标由独立 object 消息给出。
void Pipeline::publishDetection(const Frame& frame, const TargetDetection& det,
                                const Pose2D* pose) {
    if (sink_ == nullptr) return;
    std::string s = "{\"type\":\"target\"";
    s += ",\"stamp_ns\":" + std::to_string(frame.stampNs);
    s += ",\"frame\":" + std::to_string(frame.index);
    s += ",\"label\":" + jsonString(det.label);
    s += ",\"u\":" + jsonNumber(det.center.x, 1);
    s += ",\"v\":" + jsonNumber(det.center.y, 1);
    s += ",\"confidence\":" + jsonNumber(det.confidence, 3);
    s += ",\"box\":[" + jsonNumber(det.box.x, 1) + "," + jsonNumber(det.box.y, 1) +
         "," + jsonNumber(det.box.width, 1) + "," + jsonNumber(det.box.height, 1) + "]";
    if (pose != nullptr) {
        s += ",\"pose_valid\":true";
    } else {
        s += ",\"pose_valid\":false";
    }
    s += "}";
    sink_->publish(s);
}

void Pipeline::publishObject(const Frame& frame, const TrackedObject& obj) {
    if (sink_ == nullptr) return;
    std::string s = "{\"type\":\"object\"";
    s += ",\"stamp_ns\":" + std::to_string(frame.stampNs);
    s += ",\"frame\":" + std::to_string(frame.index);
    s += ",\"id\":" + std::to_string(obj.id);
    s += ",\"label\":" + jsonString(obj.label);
    s += ",\"x\":" + jsonNumber(obj.ground.x, 4);
    s += ",\"y\":" + jsonNumber(obj.ground.y, 4);
    s += ",\"confidence\":" + jsonNumber(obj.confidence, 3);
    s += ",\"hits\":" + std::to_string(obj.hits);
    s += "}";
    sink_->publish(s);
}

}  // namespace vision
