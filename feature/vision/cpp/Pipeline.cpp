#include "Pipeline.h"

#include <opencv2/imgproc.hpp>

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

    for (const auto& det : dets) {
        cv::Point2d ground;
        if (!backProjectToPlane(det.center, cam, intr, cfg_.targetHeightM, ground)) continue;

        TrackedObject* best = nullptr;
        double bestDist = cfg_.mergeRadiusM;
        for (auto& obj : objects_) {
            if (obj.label != det.label) continue;
            const double d = std::hypot(obj.ground.x - ground.x, obj.ground.y - ground.y);
            if (d < bestDist) {
                bestDist = d;
                best = &obj;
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
            obj.lastSeenNs = static_cast<double>(stampNs);
            objects_.push_back(obj);
            best = &objects_.back();
        } else {
            const double w = static_cast<double>(best->hits);
            best->ground.x = (best->ground.x * w + ground.x) / (w + 1.0);
            best->ground.y = (best->ground.y * w + ground.y) / (w + 1.0);
            best->confidence = std::max(best->confidence, static_cast<double>(det.confidence));
            best->hits += 1;
            best->misses = 0;
            best->lastSeenNs = static_cast<double>(stampNs);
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
    cfg_ = cfg;

    localizer_ = makeLocalizer(cfg_.localizer.backend);
    if (localizer_) {
        std::string sub;
        if (!localizer_->configure(cfg_, cfg_.camera.intrinsics, sub)) {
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
    if (frame.bgr.empty()) return false;

    cv::Mat gray;
    if (frame.bgr.channels() == 3) {
        cv::cvtColor(frame.bgr, gray, cv::COLOR_BGR2GRAY);
    } else {
        gray = frame.bgr;
    }

    bool didWork = false;

    // 定位：节流由定位器内部处理（跟踪每帧跑，全局重定位按周期）
    if (localizer_) {
        const int64_t t0 = cv::getTickCount();
        const Pose2D* prior = lastPose_.valid ? &lastPose_ : nullptr;
        LocalizationResult res;
        const bool ok = localizer_->process(gray, prior, res);
        out.localizeMs = 1000.0 * static_cast<double>(cv::getTickCount() - t0) /
                         cv::getTickFrequency();
        if (ok) {
            out.hasPose = true;
            out.pose = res;
            lastPose_ = res.pose;
            publishPose(frame, res, out.localizeMs);
            didWork = true;
        }
    }

    // 识别：按节流周期运行
    const bool detectDue =
        cfg_.detector.periodMs <= 0 || lastDetectNs_ == 0 ||
        (frame.stampNs - lastDetectNs_) >= static_cast<int64_t>(cfg_.detector.periodMs) * 1000000LL;
    if (detectDue) {
        const int64_t t0 = cv::getTickCount();
        std::vector<TargetDetection> dets;
        if (detector_->detect(frame.bgr, dets)) {
            out.detections = dets;
            for (const auto& d : dets) {
                publishDetection(frame, d, out.hasPose ? &out.pose.pose : nullptr);
            }
            if (cfg_.ledger.enabled) {
                const Pose2D* pose = out.hasPose ? &out.pose.pose : nullptr;
                if (pose != nullptr && out.pose.camera.valid) {
                    ledger_->update(dets, out.pose.camera, cfg_.camera.intrinsics,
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
