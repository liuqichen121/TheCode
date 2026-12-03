#include "TargetDetector.h"

#include <opencv2/calib3d.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/flann.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>

#include "Log.h"

namespace vision {
namespace {

constexpr const char* kTag = "detector";

double clamp01(double v) { return std::min(1.0, std::max(0.0, v)); }

}  // namespace

// ---------------------------------------------------------------------------
// ColorTargetDetector
// ---------------------------------------------------------------------------

bool ColorTargetDetector::configure(const VisionConfig& cfg, std::string& err) {
    cfg_ = cfg.detector;
    if (cfg_.hsv.size() % 4 != 0 || cfg_.hsv.empty()) {
        err = "detector.hsv 必须是 hmin,hmax,smin,vmin 四元组的整数倍";
        return false;
    }
    ranges_.clear();
    for (size_t i = 0; i + 3 < cfg_.hsv.size(); i += 4) {
        HsvRange r;
        r.hmin = cfg_.hsv[i];
        r.hmax = cfg_.hsv[i + 1];
        r.smin = cfg_.hsv[i + 2];
        r.vmin = cfg_.hsv[i + 3];
        ranges_.push_back(r);
    }
    kernel_ = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5));
    VLOG_INFO(kTag, "color detector: %zu HSV range(s), label=%s", ranges_.size(),
              cfg_.label.c_str());
    return true;
}

bool ColorTargetDetector::detect(const cv::Mat& bgr, std::vector<TargetDetection>& out) {
    out.clear();
    if (bgr.empty()) return false;

    cv::Mat hsv;
    cv::cvtColor(bgr, hsv, cv::COLOR_BGR2HSV);

    cv::Mat mask = cv::Mat::zeros(bgr.size(), CV_8U);
    for (const auto& r : ranges_) {
        cv::Mat part;
        cv::inRange(hsv, cv::Scalar(r.hmin, r.smin, r.vmin),
                    cv::Scalar(r.hmax, 255, 255), part);
        cv::bitwise_or(mask, part, mask);
    }
    cv::morphologyEx(mask, mask, cv::MORPH_OPEN, kernel_);
    cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, kernel_, cv::Point(-1, -1), 2);

    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

    const double totalPx = static_cast<double>(bgr.total());
    for (const auto& c : contours) {
        const double area = cv::contourArea(c);
        if (area < cfg_.minAreaPx || area > cfg_.maxAreaPx) continue;

        const cv::Rect box = cv::boundingRect(c);
        if (box.width < 6 || box.height < 6) continue;
        const double aspect = static_cast<double>(box.width) / std::max(1, box.height);
        if (aspect < 0.25 || aspect > 4.0) continue;

        std::vector<cv::Point> hull;
        cv::convexHull(c, hull);
        const double hullArea = cv::contourArea(hull);
        const double solidity = hullArea > 1.0 ? area / hullArea : 0.0;
        if (solidity < 0.6) continue;

        // 面积占比表征"目标在画面里有多大"：过小不可信，过大可能糊成一块
        const double areaRatio = area / totalPx;
        const double qArea = clamp01(areaRatio / 0.02);
        const double qSolid = clamp01((solidity - 0.6) / 0.35);

        TargetDetection det;
        det.box = cv::Rect2f(static_cast<float>(box.x), static_cast<float>(box.y),
                             static_cast<float>(box.width), static_cast<float>(box.height));
        det.center = cv::Point2f(box.x + box.width * 0.5f, box.y + box.height * 0.5f);
        det.confidence = static_cast<float>(clamp01(0.55 * qSolid + 0.45 * qArea));
        det.label = cfg_.label;
        out.push_back(det);
    }

    std::sort(out.begin(), out.end(), [](const TargetDetection& a, const TargetDetection& b) {
        return a.confidence > b.confidence;
    });
    return true;
}

// ---------------------------------------------------------------------------
// TemplateTargetDetector
// ---------------------------------------------------------------------------

bool TemplateTargetDetector::configure(const VisionConfig& cfg, std::string& err) {
    cfg_ = cfg.detector;
    if (cfg_.templateImage.empty()) {
        err = "detector.templateImage 未配置";
        return false;
    }
    templateBgr_ = cv::imread(cfg_.templateImage, cv::IMREAD_COLOR);
    if (templateBgr_.empty()) {
        err = "模板图读取失败: " + cfg_.templateImage;
        return false;
    }
    cv::cvtColor(templateBgr_, templateGray_, cv::COLOR_BGR2GRAY);
    sift_ = cv::SIFT::create(1500);
    sift_->detectAndCompute(templateGray_, cv::noArray(), templateKp_, templateDesc_);
    if (templateDesc_.rows < 10) {
        err = "模板图特征太少（纹理不足）";
        return false;
    }
    matcher_ = cv::makePtr<cv::FlannBasedMatcher>(
        cv::makePtr<cv::flann::KDTreeIndexParams>(5),
        cv::makePtr<cv::flann::SearchParams>(64));
    VLOG_INFO(kTag, "template detector: %zu keypoints from %s", templateKp_.size(),
              cfg_.templateImage.c_str());
    return true;
}

bool TemplateTargetDetector::detect(const cv::Mat& bgr, std::vector<TargetDetection>& out) {
    out.clear();
    if (bgr.empty()) return false;

    cv::Mat gray;
    cv::cvtColor(bgr, gray, cv::COLOR_BGR2GRAY);
    std::vector<cv::KeyPoint> kp;
    cv::Mat desc;
    sift_->detectAndCompute(gray, cv::noArray(), kp, desc);
    if (desc.rows < 10) return true;

    std::vector<std::vector<cv::DMatch>> knn;
    matcher_->knnMatch(templateDesc_, desc, knn, 2);

    std::vector<cv::Point2f> src, dst;
    for (const auto& pair : knn) {
        if (pair.size() < 2) continue;
        if (pair[0].distance >= 0.8 * pair[1].distance) continue;
        src.push_back(templateKp_[pair[0].queryIdx].pt);
        dst.push_back(kp[pair[0].trainIdx].pt);
    }
    if (static_cast<int>(src.size()) < 8) return true;

    cv::Mat mask;
    cv::Mat H = cv::findHomography(src, dst, cv::RANSAC, 4.0, mask, 2000, 0.995);
    if (H.empty()) return true;

    const int inliers = mask.empty() ? 0 : cv::countNonZero(mask);
    if (inliers < static_cast<int>(cfg_.templateMinInliers)) return true;

    const double h = templateGray_.rows - 1.0;
    const double w = templateGray_.cols - 1.0;
    std::vector<cv::Point2f> corners = {{0.f, 0.f}, {static_cast<float>(w), 0.f},
                                       {static_cast<float>(w), static_cast<float>(h)},
                                       {0.f, static_cast<float>(h)}};
    std::vector<cv::Point2f> proj;
    cv::perspectiveTransform(corners, proj, H);

    const cv::Rect2f box = cv::boundingRect(proj);
    const float area = box.area();
    if (area < static_cast<float>(cfg_.minAreaPx) || area > static_cast<float>(cfg_.maxAreaPx)) {
        return true;
    }
    // 单应退化检测：投影四边形面积相对模板应约等于缩放比
    const double scale = std::sqrt(std::abs(cv::contourArea(proj)) / (w * h));
    if (scale < 0.05 || scale > 20.0) return true;

    TargetDetection det;
    det.box = box;
    det.center = cv::Point2f(box.x + box.width * 0.5f, box.y + box.height * 0.5f);
    det.inliers = inliers;
    det.confidence = static_cast<float>(clamp01(0.7 * clamp01(inliers / 40.0) +
                                                0.3 * clamp01(src.size() / 120.0)));
    det.label = cfg_.label;
    out.push_back(det);
    return true;
}

std::unique_ptr<ITargetDetector> makeDetector(const std::string& backend) {
    if (backend == "color") return std::make_unique<ColorTargetDetector>();
    if (backend == "template") return std::make_unique<TemplateTargetDetector>();
    return std::make_unique<NullDetector>();
}

}  // namespace vision
