#include "Localizer.h"

#include <opencv2/calib3d.hpp>
#include <opencv2/flann.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/objdetect/aruco_detector.hpp>
#include <opencv2/video/tracking.hpp>

#include <algorithm>
#include <cmath>
#include <random>

#include "Log.h"

namespace vision {
namespace {

constexpr const char* kTag = "localizer";

double clamp01(double v) { return std::min(1.0, std::max(0.0, v)); }

cv::Mat toGray(const cv::Mat& img) {
    if (img.channels() == 1) return img;
    cv::Mat gray;
    cv::cvtColor(img, gray, cv::COLOR_BGR2GRAY);
    return gray;
}

/// 在候选点对中收集与 H 一致的内点。
std::vector<size_t> collectInliers(const cv::Mat& H,
                                   const std::vector<cv::Point2f>& src,
                                   const std::vector<cv::Point2f>& dst,
                                   const std::vector<size_t>& candidates,
                                   double thresholdPx) {
    std::vector<size_t> keep;
    if (H.empty() || candidates.empty()) return keep;
    std::vector<cv::Point2f> srcSel, dstSel;
    srcSel.reserve(candidates.size());
    dstSel.reserve(candidates.size());
    for (size_t idx : candidates) {
        srcSel.push_back(src[idx]);
        dstSel.push_back(dst[idx]);
    }
    std::vector<cv::Point2f> projected;
    cv::perspectiveTransform(srcSel, projected, H);
    for (size_t i = 0; i < projected.size(); ++i) {
        if (cv::norm(projected[i] - dstSel[i]) < thresholdPx) keep.push_back(candidates[i]);
    }
    return keep;
}

cv::Matx33d matx33(const cv::Mat& m) {
    cv::Matx33d out;
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) out(r, c) = m.at<double>(r, c);
    return out;
}

}  // namespace

// ---------------------------------------------------------------------------
// FloorPatternLocalizer
// ---------------------------------------------------------------------------

bool FloorPatternLocalizer::configure(const VisionConfig& cfg,
                                      const CameraIntrinsics& cam,
                                      std::string& err) {
    cfg_ = cfg.localizer;
    cam_ = cam;
    if (cfg_.mapImage.empty()) {
        err = "localizer.mapImage 未配置：地面定位需要一张场地图案图";
        return false;
    }
    mapGray_ = cv::imread(cfg_.mapImage, cv::IMREAD_GRAYSCALE);
    if (mapGray_.empty()) {
        err = "地图读取失败: " + cfg_.mapImage;
        return false;
    }

    mapper_.metersPerPixel = cfg_.fieldWidthM / static_cast<double>(mapGray_.cols);
    mapper_.fieldHeightM = cfg_.fieldHeightM;

    sift_ = cv::SIFT::create(cfg_.siftFeatures);
    matcher_ = cv::makePtr<cv::FlannBasedMatcher>(
        cv::makePtr<cv::flann::KDTreeIndexParams>(5),
        cv::makePtr<cv::flann::SearchParams>(64));

    std::vector<cv::KeyPoint> kp;
    sift_->detectAndCompute(mapGray_, cv::noArray(), kp, descriptors_);
    keypointMapPx_.reserve(kp.size());
    for (const auto& k : kp) keypointMapPx_.push_back(k.pt);

    if (descriptors_.rows < cfg_.minInliers) {
        err = "地图特征太少，检查地图图是否为空或过于单调";
        return false;
    }
    VLOG_INFO(kTag, "map %dx%d (%.3f mm/px), features=%d", mapGray_.cols, mapGray_.rows,
              mapper_.metersPerPixel * 1000.0, descriptors_.rows);
    return true;
}

void FloorPatternLocalizer::reset() {
    seeded_ = false;
    prevGray_.release();
    trackMapPx_.clear();
    trackImgPx_.clear();
}

bool FloorPatternLocalizer::acceptPose(const CameraPose& pose, double* heightErrorOut) const {
    if (!pose.valid) return false;
    const cv::Vec3d C = cameraCenter(pose);
    const double heightErr = std::abs(C[2] - cfg_.cameraHeightM);
    if (heightErrorOut) *heightErrorOut = heightErr;
    if (heightErr > cfg_.heightToleranceM) return false;

    const double margin = 0.3;
    if (C[0] < -margin || C[0] > cfg_.fieldWidthM + margin) return false;
    if (C[1] < -margin || C[1] > cfg_.fieldHeightM + margin) return false;
    return true;
}

bool FloorPatternLocalizer::refineWithInliers(const std::vector<cv::Point2f>& mapPts,
                                              const std::vector<cv::Point2f>& imgPts,
                                              LocalizationResult& out) {
    cv::Mat mask;
    cv::Mat H = cv::findHomography(mapPts, imgPts, cv::RANSAC, cfg_.ransacPx, mask,
                                   3000, 0.999);
    if (H.empty()) return false;

    std::vector<size_t> all(mapPts.size());
    for (size_t i = 0; i < all.size(); ++i) all[i] = i;
    std::vector<size_t> inliers = collectInliers(H, mapPts, imgPts, all, cfg_.ransacPx);
    if (static_cast<int>(inliers.size()) < cfg_.minInliers) return false;

    std::vector<cv::Point2f> src, dst;
    src.reserve(inliers.size());
    dst.reserve(inliers.size());
    for (size_t idx : inliers) {
        src.push_back(mapPts[idx]);
        dst.push_back(imgPts[idx]);
    }
    cv::Mat Href = cv::findHomography(src, dst, 0);
    if (Href.empty()) Href = H;

    const cv::Matx33d Hm = matx33(Href);
    CameraPose camPose;
    double heightErr = 0.0;
    if (!poseFromPlaneHomography(Hm, cam_, mapper_, camPose)) return false;
    if (!acceptPose(camPose, &heightErr)) return false;

    // 重投影残差（像素），用于确定率
    std::vector<cv::Point2f> proj;
    cv::perspectiveTransform(src, proj, Href);
    double sum = 0.0;
    for (size_t i = 0; i < proj.size(); ++i) {
        const double d = cv::norm(proj[i] - dst[i]);
        sum += d * d;
    }
    const double rms = std::sqrt(sum / std::max<size_t>(1, proj.size()));

    out.camera = camPose;
    out.pose = pose2DFromCamera(camPose);
    out.inliers = static_cast<int>(inliers.size());
    out.reprojRmsPx = rms;
    out.backend = name();

    const double qInliers = clamp01(static_cast<double>(out.inliers) / 60.0);
    const double qRms = clamp01(1.0 - rms / (cfg_.ransacPx * 1.5));
    const double qHeight = clamp01(1.0 - heightErr / std::max(1e-6, cfg_.heightToleranceM));
    out.confidence = clamp01(0.5 * qInliers + 0.3 * qRms + 0.2 * qHeight);

    // 跟踪种子：内点作为下一帧的光流初始点
    trackMapPx_ = std::move(src);
    trackImgPx_ = std::move(dst);
    seeded_ = true;
    return true;
}

bool FloorPatternLocalizer::recoverGlobal(const cv::Mat& gray,
                                          const Pose2D* prior,
                                          LocalizationResult& out) {
    std::vector<cv::KeyPoint> kp;
    cv::Mat desc;
    sift_->detectAndCompute(gray, cv::noArray(), kp, desc);
    if (desc.rows < cfg_.minInliers) {
        if (++diagCounter_ % 30 == 1) {
            VLOG_WARN(kTag, "当前帧可用特征过少（%d），画面可能过曝/过暗/失焦", desc.rows);
        }
        return false;
    }

    std::vector<std::vector<cv::DMatch>> knn;
    matcher_->knnMatch(descriptors_, desc, knn, 2);

    std::vector<cv::Point2f> mapPts, imgPts;
    mapPts.reserve(knn.size());
    imgPts.reserve(knn.size());
    for (const auto& pair : knn) {
        if (pair.size() < 2) continue;
        const cv::DMatch& m = pair[0];
        const cv::DMatch& n = pair[1];
        if (m.distance >= cfg_.ratio * n.distance) continue;
        const cv::Point2f mp = keypointMapPx_[m.queryIdx];
        if (cfg_.searchRadiusM > 0.0 && prior != nullptr && prior->valid) {
            const cv::Point2d g = mapper_.mapPxToGround(mp.x, mp.y);
            if (std::hypot(g.x - prior->x, g.y - prior->y) > cfg_.searchRadiusM) continue;
        }
        mapPts.push_back(mp);
        imgPts.push_back(kp[m.trainIdx].pt);
    }
    out.goodMatches = static_cast<int>(mapPts.size());
    if (out.goodMatches < cfg_.minInliers) {
        if (++diagCounter_ % 30 == 1) {
            VLOG_WARN(kTag,
                      "匹配不足：query 特征 %d，通过比率测试 %d，要求 >= %d。"
                      "地图纹理可能太单调（纯色/低对比），换 aruco 后端或换印刷图案。",
                      desc.rows, out.goodMatches, cfg_.minInliers);
        }
        return false;
    }

    // 多假设：整集失败时用随机子集绕开占多数的伪一致解
    std::mt19937 rng(0x5EEDu + static_cast<unsigned>(gray.rows * 31 + gray.cols));
    std::vector<size_t> all(mapPts.size());
    for (size_t i = 0; i < all.size(); ++i) all[i] = i;

    LocalizationResult best;
    bool hasBest = false;
    const int tries = std::max(1, cfg_.maxHypotheses);
    for (int t = 0; t < tries; ++t) {
        std::vector<size_t> subset;
        if (t == 0) {
            subset = all;
        } else {
            std::uniform_real_distribution<double> uni(0.0, 1.0);
            subset.reserve(all.size() / 2 + 1);
            for (size_t idx : all) {
                if (uni(rng) < 0.5) subset.push_back(idx);
            }
        }
        if (static_cast<int>(subset.size()) < cfg_.minInliers) continue;

        std::vector<cv::Point2f> src, dst;
        src.reserve(subset.size());
        dst.reserve(subset.size());
        for (size_t idx : subset) {
            src.push_back(mapPts[idx]);
            dst.push_back(imgPts[idx]);
        }
        cv::Mat mask;
        cv::Mat H = cv::findHomography(src, dst, cv::RANSAC, cfg_.ransacPx, mask, 2000, 0.999);
        if (H.empty()) continue;

        // 在全集上验证并重估
        LocalizationResult cand;
        cand.goodMatches = out.goodMatches;
        if (!refineWithInliers(mapPts, imgPts, cand)) continue;
        if (prior != nullptr && prior->valid) {
            const double dYaw = std::abs(wrapPi(cand.pose.yaw - prior->yaw));
            if (dYaw > deg2rad(60.0)) cand.confidence *= 0.35;  // 镜像解降权而非直接丢弃
        }
        if (!hasBest || cand.confidence > best.confidence) {
            best = cand;
            hasBest = true;
        }
        if (best.confidence > 0.8) break;
    }

    if (!hasBest) {
        if (++diagCounter_ % 30 == 1) {
            VLOG_WARN(kTag,
                      "重定位失败：%d 组匹配里没有一致的平面解（相机高度/场地尺寸/内参"
                      "与地图不符时会出现）。检查 cameraHeightM 与 mm/px。",
                      out.goodMatches);
        }
        seeded_ = false;
        return false;
    }
    out = best;
    out.tracked = false;
    out.backend = name();
    lastPose_ = out.pose;
    hasLastPose_ = true;
    return true;
}

bool FloorPatternLocalizer::trackFrame(const cv::Mat& gray, LocalizationResult& out) {
    if (!seeded_ || prevGray_.empty() || trackImgPx_.size() < 10) return false;

    const auto crit = cv::TermCriteria(cv::TermCriteria::COUNT + cv::TermCriteria::EPS, 30, 0.01);
    std::vector<cv::Point2f> next, back;
    std::vector<uchar> st1, st2;
    std::vector<float> err1, err2;

    cv::calcOpticalFlowPyrLK(prevGray_, gray, trackImgPx_, next, st1, err1, cv::Size(21, 21), 3, crit);
    if (next.size() != trackImgPx_.size()) return false;
    cv::calcOpticalFlowPyrLK(gray, prevGray_, next, back, st2, err2, cv::Size(21, 21), 3, crit);
    if (back.size() != next.size()) return false;

    std::vector<cv::Point2f> src, dst;
    for (size_t i = 0; i < next.size(); ++i) {
        if (st1[i] == 0 || st2[i] == 0) continue;
        if (cv::norm(back[i] - trackImgPx_[i]) > 1.0) continue;  // 前后向校验
        src.push_back(trackMapPx_[i]);
        dst.push_back(next[i]);
    }
    if (static_cast<int>(src.size()) < cfg_.minTrackPoints) {
        seeded_ = false;
        return false;
    }
    // 跟踪点掉到阈值以下：本帧仍用跟踪结果，但下一帧强制全局重定位刷新种子
    const bool needReseed = static_cast<int>(src.size()) < cfg_.reseedPoints;

    cv::Mat mask;
    cv::Mat H = cv::findHomography(src, dst, cv::RANSAC, 2.0, mask, 500, 0.995);
    if (H.empty()) {
        seeded_ = false;
        return false;
    }

    std::vector<size_t> all(src.size());
    for (size_t i = 0; i < all.size(); ++i) all[i] = i;
    std::vector<size_t> inliers = collectInliers(H, src, dst, all, 2.0);
    if (static_cast<int>(inliers.size()) < cfg_.minTrackPoints) {
        seeded_ = false;
        return false;
    }

    const cv::Matx33d Hm = matx33(H);
    CameraPose camPose;
    double heightErr = 0.0;
    if (!poseFromPlaneHomography(Hm, cam_, mapper_, camPose) || !acceptPose(camPose, &heightErr)) {
        seeded_ = false;
        return false;
    }

    std::vector<cv::Point2f> keepSrc, keepDst;
    keepSrc.reserve(inliers.size());
    keepDst.reserve(inliers.size());
    for (size_t idx : inliers) {
        keepSrc.push_back(src[idx]);
        keepDst.push_back(dst[idx]);
    }
    trackMapPx_ = keepSrc;
    trackImgPx_ = keepDst;

    const Pose2D pose = pose2DFromCamera(camPose);
    // 跟踪是相对的：单帧跳变过大说明点跟丢了，宁可丢弃交给全局重定位
    if (hasLastPose_) {
        const double jump = std::hypot(pose.x - lastPose_.x, pose.y - lastPose_.y);
        const double dYaw = std::abs(wrapPi(pose.yaw - lastPose_.yaw));
        if (jump > 0.5 || dYaw > deg2rad(25.0)) {
            seeded_ = false;
            return false;
        }
    }

    out.camera = camPose;
    out.pose = pose;
    out.inliers = static_cast<int>(inliers.size());
    out.goodMatches = static_cast<int>(src.size());
    out.reprojRmsPx = 0.0;
    out.tracked = true;
    out.backend = name();
    const double qPts = clamp01(static_cast<double>(out.inliers) / 40.0);
    const double qHeight = clamp01(1.0 - heightErr / std::max(1e-6, cfg_.heightToleranceM));
    out.confidence = clamp01(0.7 * qPts + 0.3 * qHeight) * 0.9;  // 跟踪态略降权
    lastPose_ = pose;
    hasLastPose_ = true;
    if (needReseed) seeded_ = false;
    return true;
}

bool FloorPatternLocalizer::process(const cv::Mat& gray, const Pose2D* prior,
                                    LocalizationResult& out) {
    const cv::Mat g = toGray(gray);
    if (g.empty()) return false;

    const int64_t now = cv::getTickCount();
    const int64_t periodTicks =
        static_cast<int64_t>(cfg_.periodMs * 0.001 * cv::getTickFrequency());
    const bool globalDue =
        forceGlobal_ || lastGlobalTick_ == 0 || periodTicks <= 0 ||
        (now - lastGlobalTick_) >= periodTicks;

    if (cfg_.tracking && seeded_) {
        // 到点就先用全局重定位校准（消除跟踪漂移），失败再退回跟踪
        if (globalDue && recoverGlobal(g, prior, out)) {
            lastGlobalTick_ = now;
            forceGlobal_ = false;
            prevGray_ = g;
            return true;
        }
        if (trackFrame(g, out)) {
            prevGray_ = g;
            return true;
        }
        forceGlobal_ = true;  // 跟踪断了：立刻做全局重定位
    }

    if (!globalDue) {
        prevGray_ = g;
        return false;  // 节流中且没有可用跟踪
    }

    const bool ok = recoverGlobal(g, prior, out);
    forceGlobal_ = false;
    if (ok) lastGlobalTick_ = now;
    prevGray_ = g;
    return ok;
}

// ---------------------------------------------------------------------------
// ArucoLocalizer
// ---------------------------------------------------------------------------

namespace {

cv::aruco::PredefinedDictionaryType dictionaryFromName(const std::string& name) {
    if (name == "DICT_4X4_100") return cv::aruco::DICT_4X4_100;
    if (name == "DICT_5X5_50") return cv::aruco::DICT_5X5_50;
    if (name == "DICT_5X5_100") return cv::aruco::DICT_5X5_100;
    if (name == "DICT_6X6_50") return cv::aruco::DICT_6X6_50;
    if (name == "DICT_6X6_100") return cv::aruco::DICT_6X6_100;
    if (name == "DICT_APRILTAG_16h5") return cv::aruco::DICT_APRILTAG_16h5;
    return cv::aruco::DICT_4X4_50;
}

}  // namespace

bool ArucoLocalizer::configure(const VisionConfig& cfg, const CameraIntrinsics& cam,
                               std::string& err) {
    cfg_ = cfg.aruco;
    cam_ = cam;
    periodMs_ = cfg.localizer.periodMs;
    tags_.clear();
    if (cfg_.layout.size() % 4 != 0) {
        err = "aruco.layout 必须是 id,x,y,yaw_deg 四元组的整数倍";
        return false;
    }
    for (size_t i = 0; i + 3 < cfg_.layout.size(); i += 4) {
        TagPose tag;
        tag.id = static_cast<int>(std::lround(cfg_.layout[i]));
        tag.center = {cfg_.layout[i + 1], cfg_.layout[i + 2]};
        tag.yawDeg = cfg_.layout[i + 3];
        tags_.push_back(tag);
    }
    const auto dict = cv::aruco::getPredefinedDictionary(dictionaryFromName(cfg_.dictionary));
    detector_ = cv::makePtr<cv::aruco::ArucoDetector>(dict, cv::aruco::DetectorParameters());
    configured_ = true;
    VLOG_INFO(kTag, "aruco backend ready, %zu tags", tags_.size());
    return true;
}

bool ArucoLocalizer::process(const cv::Mat& gray, const Pose2D*, LocalizationResult& out) {
    if (!configured_ || tags_.empty()) return false;

    const int64_t now = cv::getTickCount();
    const int64_t periodTicks =
        static_cast<int64_t>(periodMs_ * 0.001 * cv::getTickFrequency());
    if (lastRunTick_ != 0 && periodTicks > 0 && (now - lastRunTick_) < periodTicks) return false;
    lastRunTick_ = now;

    const cv::Mat g = toGray(gray);

    std::vector<std::vector<cv::Point2f>> corners;
    std::vector<int> ids;
    std::vector<std::vector<cv::Point2f>> rejected;
    detector_->detectMarkers(g, corners, ids, rejected);
    if (ids.empty()) return false;

    const float half = static_cast<float>(cfg_.tagSizeM * 0.5);
    std::vector<cv::Point3f> objPts;
    std::vector<cv::Point2f> imgPts;
    for (size_t i = 0; i < ids.size(); ++i) {
        const TagPose* tag = nullptr;
        for (const auto& t : tags_) {
            if (t.id == ids[i]) {
                tag = &t;
                break;
            }
        }
        if (tag == nullptr) continue;
        const double yaw = deg2rad(tag->yawDeg);
        const double c = std::cos(yaw), s = std::sin(yaw);
        // 标签局部 (u,v) -> 场地 (x,y)，与 aruco 角点顺序 TL,TR,BR,BL 对应
        const cv::Point2f local[4] = {{-half, half}, {half, half}, {half, -half}, {-half, -half}};
        for (int k = 0; k < 4; ++k) {
            const double gx = tag->center.x + c * local[k].x - s * local[k].y;
            const double gy = tag->center.y + s * local[k].x + c * local[k].y;
            objPts.emplace_back(static_cast<float>(gx), static_cast<float>(gy), 0.0f);
            imgPts.push_back(corners[i][k]);
        }
    }
    if (objPts.size() < 4) return false;

    cv::Mat rvec, tvec;
    bool ok = cv::solvePnP(objPts, imgPts, cam_.K(), cam_.distCoeffs(), rvec, tvec, false,
                           cv::SOLVEPNP_SQPNP);
    if (!ok) {
        ok = cv::solvePnP(objPts, imgPts, cam_.K(), cam_.distCoeffs(), rvec, tvec, false,
                          cv::SOLVEPNP_ITERATIVE);
    }
    if (!ok) return false;

    std::vector<cv::Point2f> proj;
    cv::projectPoints(objPts, rvec, tvec, cam_.K(), cam_.distCoeffs(), proj);
    double sum = 0.0;
    for (size_t i = 0; i < proj.size(); ++i) {
        const double d = cv::norm(proj[i] - imgPts[i]);
        sum += d * d;
    }
    const double rms = std::sqrt(sum / proj.size());
    if (rms > 3.0) return false;

    CameraPose camPose;
    cv::Mat R;
    cv::Rodrigues(rvec, R);
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) camPose.R(r, c) = R.at<double>(r, c);
    camPose.t = {tvec.at<double>(0), tvec.at<double>(1), tvec.at<double>(2)};
    camPose.valid = true;

    const cv::Vec3d C = cameraCenter(camPose);
    if (C[2] <= 0.0) return false;

    out.camera = camPose;
    out.pose = pose2DFromCamera(camPose);
    out.inliers = static_cast<int>(objPts.size() / 4);
    out.goodMatches = out.inliers;
    out.reprojRmsPx = rms;
    out.tracked = false;
    out.backend = name();
    out.confidence = clamp01(0.6 * clamp01(out.inliers / 3.0) +
                             0.4 * clamp01(1.0 - rms / 3.0));
    return true;
}

std::unique_ptr<ILocalizer> makeLocalizer(const std::string& backend) {
    if (backend == "aruco") return std::make_unique<ArucoLocalizer>();
    if (backend == "none") return nullptr;
    return std::make_unique<FloorPatternLocalizer>();
}

}  // namespace vision
