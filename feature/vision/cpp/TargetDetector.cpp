/**
 * 二维目标检测：在输入 BGR 图像中给出目标框、中心和质量分。
 * 【输入参数】
 *   configure 读取 detector.backend、label、minAreaPx/maxAreaPx；
 *   color 读取 hsv（每组 hmin,hmax,smin,vmin），template 读取 templateImage、
 *   templateMinInliers。运行周期 periodMs 由 Pipeline 调度，本文件不自行节流。
 * 【实现步骤】
 *   1. 颜色后端：BGR 转 HSV，多段色域取并集；开运算去散点、闭运算填补间隙。
 *   2. 提取外轮廓，按面积、最小尺寸、长宽比、凸包填充率筛选，再按质量分排序。
 *   3. 模板后端：缓存模板 SIFT；每帧做特征比率测试、RANSAC 单应估计，
 *      校验内点数与投影缩放范围，再用模板四角投影形成检测框。
 *   4. none 后端清空结果并成功返回，便于单独调试定位链路。
 * 【提供结果】
 *   out 为 TargetDetection 列表，坐标均为输入图像像素；true 且空列表表示没有检出。
 *   非空输入且具备特征不代表一定有目标；空图像对实际检测后端返回 false。
 * 【使用限制】
 *   label 由配置统一赋值；颜色检测不能分辨动物类别，模板后端每帧最多输出一个实例。
 *   confidence 为启发式分数，非分类概率；模板法更适合有纹理、近似平面的外观。
 *   YOLO 推理实现在 YoloDetector.cpp；此文件不计算目标场地坐标。
 */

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

// 四元组描述一个 HSV 色域，S/V 仅给下限，上限固定 255；跨首尾色相可分为两组。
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
    // 开运算先去小噪点，闭运算再连接邻近区域；过强形态学操作也可能把贴近目标合并。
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

        // 凸包填充率=轮廓面积/凸包面积，用于剔除过于稀碎、凹陷的区域；不是类别识别。
        std::vector<cv::Point> hull;
        cv::convexHull(c, hull);
        const double hullArea = cv::contourArea(hull);
        const double solidity = hullArea > 1.0 ? area / hullArea : 0.0;
        if (solidity < 0.6) continue;

        // 面积占比越大，qArea 越高，达到画面 2% 后饱和；大块误检由上面的 maxAreaPx 过滤。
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

// 模板特征只在初始化提取；模板必须有足够纹理，纯色玩偶轮廓难以支持 SIFT 匹配。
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
    // 这里 query 是模板、train 是当前画面，与地面定位查询方向不同。
    // 比率阈值 0.8 和下面 RANSAC 的 4 像素门限是本后端固定值，不读 localizer 配置。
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

    // 单应将模板四个边角映射到当前图像，再取轴对齐外接矩形；框可能超出图像边界。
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
    // 面积比开平方近似线性缩放，剔除极端放大/缩小；这不是完整的单应退化检测。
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

// 工厂只负责实例化；未知名称会落到空检测器，因此上层须先执行统一配置校验。
std::unique_ptr<ITargetDetector> makeDetector(const std::string& backend) {
    if (backend == "yolo") return std::make_unique<YoloTargetDetector>();
    if (backend == "color") return std::make_unique<ColorTargetDetector>();
    if (backend == "template") return std::make_unique<TemplateTargetDetector>();
    return std::make_unique<NullDetector>();
}

}  // namespace vision
