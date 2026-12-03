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

bool Pipeline::init(const VisionConfig& cfg, std::string& err) {
    if (!validateVisionConfig(cfg, err)) return false;
    cfg_ = cfg;
    lastPose_ = {};
    lastDetectNs_ = lastFrameNs_ = -1;
    undistortMap1_.release();
    undistortMap2_.release();
    processingIntrinsics_ = cfg.camera.intrinsics;
    rectify_ = cv::norm(processingIntrinsics_.dist) > 0.0;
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
    if (!out.hasPose) {
        lastPose_ = {};
        publishInvalidPose(frame);
    }

    // 识别：按节流周期运行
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
