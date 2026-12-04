/**
 * 全局定位与短时跟踪：根据已知场地图案或已布置标签估计相机绝对位置。
 * 【输入参数】
 *   configure 读取 localizer 的地图、场地尺寸、相机高度容差、SIFT/比率测试/RANSAC、
 *   多假设数量、搜索半径、跟踪点数和周期参数；标签后端另读取 aruco 字典及布局。
 *   process 接收当前灰度图、可选先验位姿、帧时间戳；内参由流水线传入并匹配处理图像。
 * 【地面图案步骤】
 *   1. 初始化时提取整张正射地图的 SIFT 特征，并确认地图宽高比与场地一致。
 *   2. 全局阶段提取当前特征，以 FLANN 查询地图，做比率筛选与地图匹配去重。
 *   3. 用整集及随机子集生成 RANSAC 单应候选；重估内点、分解位姿，
 *      检查高度/场内范围/正深度，按内点、重投影残差和高度误差选择候选。
 *   4. 间隔帧使用双向 LK 光流维持地图点对应关系，并检查点数、几何与单帧跳变。
 *   5. 周期到期、跟踪失效或超时触发全局定位；局部先验失败时可退回全地图。
 * 【标签步骤与输出】
 *   ArUco 后端将已知标签角点拼成世界点，用 PnP 恢复位姿并校验重投影误差。
 *   返回 LocalizationResult：场地米制位置、弧度 yaw、R/t、质量分、内点与像素 RMS。
 * 【使用限制】
 *   质量分是启发式评分，未经统计标定；图案后端要求可见平面纹理且已有正确地图。
 *   标签仅为备用后端，能否在比赛场地布置需另行确认；本文件不自动建立未知地图。
 */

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

int64_t processingTimeNs() {
    return static_cast<int64_t>(cv::getTickCount() * (1e9 / cv::getTickFrequency()));
}

}  // namespace

// ---------------------------------------------------------------------------
// FloorPatternLocalizer
// ---------------------------------------------------------------------------

// 配置阶段只提取一次地图特征；后续每帧只提取查询图特征，减少重复计算。
// 比例来自场地宽/地图列数，地图高必须与同一米/像素比例相符。
bool FloorPatternLocalizer::configure(const VisionConfig& cfg,
                                      const CameraIntrinsics& cam,
                                      std::string& err) {
    cfg_ = cfg.localizer;
    cam_ = cam;
    reset();
    keypointMapPx_.clear();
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
    const double expectedHeight = cfg_.fieldHeightM / mapper_.metersPerPixel;
    if (std::abs(expectedHeight - mapGray_.rows) > std::max(1.0, 0.01 * expectedHeight)) {
        err = "地图宽高比与场地不一致；请提供等比例的正射地图";
        return false;
    }

    sift_ = cv::SIFT::create(cfg_.siftFeatures, 3, cfg_.siftContrastThreshold);
    matcher_ = cv::makePtr<cv::FlannBasedMatcher>(
        cv::makePtr<cv::flann::KDTreeIndexParams>(5),
        cv::makePtr<cv::flann::SearchParams>(64));

    std::vector<cv::KeyPoint> kp;
    // 10cm近景会放大原印刷像素；仅在初始化时放大地图提特征，描述子保留此尺度，
    // 地图匹配点稍后还原到原像素坐标。场地米/像素比例不随这个工作图改变。
    cv::Mat featureMap = mapGray_;
    if (cfg_.mapFeatureScale > 1.0)
        cv::resize(mapGray_, featureMap, {}, cfg_.mapFeatureScale, cfg_.mapFeatureScale, cv::INTER_CUBIC);
    if (cfg_.mapGridSize > 0) {
        // 波浪等高对比区域会占满全图前N个特征，导致云层几乎没有地图参照。
        // 先检测候选，各网格保留响应最好的配额，再将空余预算分给其余强特征。
        auto mapSift = cv::SIFT::create(0, 3, cfg_.siftContrastThreshold);
        std::vector<cv::KeyPoint> candidates;
        mapSift->detect(featureMap, candidates);
        std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) {
            return a.response > b.response;
        });
        const int cols = cfg_.mapGridSize;
        const int rows = std::max(1, static_cast<int>(std::lround(cols * featureMap.rows / double(featureMap.cols))));
        const int quota = cfg_.siftFeatures / (rows * cols);
        std::vector<int> counts(rows * cols, 0);
        std::vector<bool> selected(candidates.size(), false);
        for (size_t i = 0; i < candidates.size() && kp.size() < static_cast<size_t>(cfg_.siftFeatures); ++i) {
            const auto& point = candidates[i];
            const int col = std::clamp(static_cast<int>(point.pt.x * cols / featureMap.cols), 0, cols-1);
            const int row = std::clamp(static_cast<int>(point.pt.y * rows / featureMap.rows), 0, rows-1);
            if (counts[row * cols + col] >= quota) continue;
            ++counts[row * cols + col]; selected[i] = true; kp.push_back(point);
        }
        for (size_t i = 0; i < candidates.size() && kp.size() < static_cast<size_t>(cfg_.siftFeatures); ++i)
            if (!selected[i]) kp.push_back(candidates[i]);
        sift_->compute(featureMap, kp, descriptors_);
    } else {
        sift_->detectAndCompute(featureMap, cv::noArray(), kp, descriptors_);
    }
    for (auto& point : kp) {
        point.pt.x *= static_cast<float>(mapGray_.cols) / featureMap.cols;
        point.pt.y *= static_cast<float>(mapGray_.rows) / featureMap.rows;
    }
    keypointMapPx_.reserve(kp.size());
    for (const auto& k : kp) keypointMapPx_.push_back(k.pt);

    if (descriptors_.rows < cfg_.minInliers) {
        err = "地图特征太少，检查地图图是否为空或过于单调";
        return false;
    }
    // 地图固定：只构建一次 KD 树；特征不足时先退出，避免用空描述子建立索引。
    matcher_->add(std::vector<cv::Mat>{descriptors_});
    matcher_->train();
    VLOG_INFO(kTag, "map %dx%d (%.3f mm/px), features=%d", mapGray_.cols, mapGray_.rows,
              mapper_.metersPerPixel * 1000.0, descriptors_.rows);
    return true;
}

// 清除帧间状态与计时，不重读地图；时间倒退、尺寸变化或上层重置后从全局定位开始。
void FloorPatternLocalizer::reset() {
    seeded_ = false;
    prevGray_.release();
    trackMapPx_.clear();
    trackImgPx_.clear();
    lastGlobalAttemptNs_ = lastGlobalSuccessNs_ = -1;
    forceGlobal_ = true;
    hasLastPose_ = false;
}

// 高度接近实测安装高度且光心落在场地附近才接受；边界额外容许 0.3 米误差。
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

// 候选验证不直接提交跟踪缓存：先在全部匹配上选内点、重拟合，再校验物理解和评分。
// seedMap/seedImage 是该候选成对的地图/图像点，仅最优候选最终写入跟踪状态。
bool FloorPatternLocalizer::refineWithInliers(const cv::Mat& hypothesis,
                                              const std::vector<cv::Point2f>& mapPts,
                                              const std::vector<cv::Point2f>& imgPts,
                                              LocalizationResult& out,
                                              std::vector<cv::Point2f>& seedMap,
                                              std::vector<cv::Point2f>& seedImage) {
    const cv::Mat& H = hypothesis;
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
    for (const auto& point : src) {
        const auto ground = mapper_.mapPxToGround(point.x, point.y);
        const cv::Vec3d cameraPoint = camPose.R * cv::Vec3d(ground.x, ground.y, 0.0) + camPose.t;
        if (cameraPoint[2] <= 0.0) return false;
    }

    // 重投影残差（像素）：将地图内点投回画面后与观测比较，用于质量评分。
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
    if (!out.pose.valid) return false;
    out.inliers = static_cast<int>(inliers.size());
    out.reprojRmsPx = rms;
    out.backend = name();

    const double qInliers = clamp01(static_cast<double>(out.inliers) / 60.0);
    const double qRms = clamp01(1.0 - rms / (cfg_.ransacPx * 1.5));
    const double qHeight = clamp01(1.0 - heightErr / std::max(1e-6, cfg_.heightToleranceM));
    out.confidence = clamp01(0.5 * qInliers + 0.3 * qRms + 0.2 * qHeight);

    // 候选只返回自己的种子，不修改跟踪状态；最终仅提交最优候选。
    seedMap = std::move(src);
    seedImage = std::move(dst);
    return true;
}

// 全局恢复不依赖已有跟踪；prior 只限制搜索/调整评分，局部失败的全图重试由 process 控制。
bool FloorPatternLocalizer::recoverGlobal(const cv::Mat& gray,
                                          const Pose2D* prior,
                                          LocalizationResult& out) {
    std::vector<cv::KeyPoint> kp;
    cv::Mat desc;
    // 低安装高度会把地面纹理放大；缩小查询图也可改善与正射地图的尺度匹配。
    // 只缩小全局SIFT，不改几何内参/光流图像；关键点按实际缩放比例还原。
    cv::Mat query = gray;
    if (cfg_.queryScale < 1.0) {
        const cv::Size size(std::max(16, static_cast<int>(std::lround(gray.cols * cfg_.queryScale))),
                            std::max(16, static_cast<int>(std::lround(gray.rows * cfg_.queryScale))));
        cv::resize(gray, query, size, 0, 0, cv::INTER_AREA);
    }
    sift_->detectAndCompute(query, cv::noArray(), kp, desc);
    if (query.size() != gray.size()) for (auto& point : kp) {
        point.pt.x *= static_cast<float>(gray.cols) / query.cols;
        point.pt.y *= static_cast<float>(gray.rows) / query.rows;
    }
    if (desc.rows < cfg_.minInliers) {
        if (++diagCounter_ % 30 == 1) {
            VLOG_WARN(kTag, "当前帧可用特征过少（%d），画面可能过曝/过暗/失焦", desc.rows);
        }
        return false;
    }

    std::vector<std::vector<cv::DMatch>> knn;
    // 从当前画面查询地图；反方向在低分辨率画面中容易把很多地图点挤到同一像素。
    matcher_->knnMatch(desc, knn, 2);

    std::vector<cv::Point2f> mapPts, imgPts;
    mapPts.reserve(knn.size());
    imgPts.reserve(knn.size());
    std::vector<cv::DMatch> matches;
    for (const auto& pair : knn) {
        if (pair.size() < 2) continue;
        const cv::DMatch& m = pair[0];
        const cv::DMatch& n = pair[1];
        // 最近邻和次近邻过于相似表示匹配不唯一；ratio 越小，筛选越严格。
        if (m.distance >= cfg_.ratio * n.distance) continue;
        matches.push_back(m);
    }
    std::sort(matches.begin(), matches.end(),
               [](const cv::DMatch& a, const cv::DMatch& b) { return a.distance < b.distance; });
    // 按匹配距离从好到差保留每个地图点的一条对应关系，避免同一点被重复计作证据。
    std::vector<bool> usedMap(keypointMapPx_.size(), false);
    for (const auto& m : matches) {
        if (usedMap[m.trainIdx]) continue;
        const cv::Point2f mp = keypointMapPx_[m.trainIdx];
        if (cfg_.searchRadiusM > 0.0 && prior != nullptr && prior->valid) {
            const cv::Point2d g = mapper_.mapPxToGround(mp.x, mp.y);
            if (std::hypot(g.x - prior->x, g.y - prior->y) > cfg_.searchRadiusM) continue;
        }
        usedMap[m.trainIdx] = true;
        mapPts.push_back(mp);
        imgPts.push_back(kp[m.queryIdx].pt);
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
    std::vector<cv::Point2f> bestMap, bestImage;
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
        std::vector<cv::Point2f> candidateMap, candidateImage;
        cand.goodMatches = out.goodMatches;
        if (!refineWithInliers(H, mapPts, imgPts, cand, candidateMap, candidateImage)) continue;
        if (prior != nullptr && prior->valid) {
            const double dYaw = std::abs(wrapPi(cand.pose.yaw - prior->yaw));
            if (dYaw > deg2rad(60.0)) cand.confidence *= 0.35;  // 镜像解降权而非直接丢弃
        }
        if (!hasBest || cand.confidence > best.confidence) {
            best = cand;
            bestMap = std::move(candidateMap);
            bestImage = std::move(candidateImage);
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
        return false;
    }
    out = best;
    out.tracked = false;
    out.backend = name();
    lastPose_ = out.pose;
    hasLastPose_ = true;
    trackMapPx_ = std::move(bestMap);
    trackImgPx_ = std::move(bestImage);
    seeded_ = true;
    return true;
}

// 光流只更新画面中的位置，地图点保持不变；由新旧对应重算绝对单应，不对 x/y 直接积分。
bool FloorPatternLocalizer::trackFrame(const cv::Mat& gray, LocalizationResult& out) {
    if (!seeded_ || prevGray_.empty() ||
        trackImgPx_.size() < static_cast<size_t>(cfg_.minTrackPoints)) return false;

    const auto crit = cv::TermCriteria(cv::TermCriteria::COUNT + cv::TermCriteria::EPS, 30, 0.01);
    std::vector<cv::Point2f> next, back;
    std::vector<uchar> st1, st2;
    std::vector<float> err1, err2;

    // 先从上一帧跟到当前帧，再反向跟回；回程偏差超过 1 像素的点丢弃。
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
    if (!pose.valid) { seeded_ = false; return false; }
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
    std::vector<cv::Point2f> projections;
    cv::perspectiveTransform(keepSrc, projections, H);
    double squaredError = 0.0;
    for (size_t i = 0; i < projections.size(); ++i) {
        const double error = cv::norm(projections[i] - keepDst[i]);
        squaredError += error * error;
    }
    out.reprojRmsPx = std::sqrt(squaredError / projections.size());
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

// 时序入口：优先到期的全局校准，未到期时尝试跟踪；失效/过期可立即全局恢复。
// 传入 stampNs>=0 时使用数据时间，-1 才回退为处理时钟；每次先清空 out。
bool FloorPatternLocalizer::process(const cv::Mat& gray, const Pose2D* prior,
                                    LocalizationResult& out, int64_t stampNs) {
    out = {};
    const cv::Mat g = toGray(gray);
    if (g.empty()) return false;
    const int64_t now = stampNs >= 0 ? stampNs : processingTimeNs();
    if (lastGlobalAttemptNs_ > now) reset();
    if (!prevGray_.empty() && prevGray_.size() != g.size()) reset();
    const bool globalDue = forceGlobal_ || lastGlobalAttemptNs_ < 0 || cfg_.periodMs == 0 ||
        now - lastGlobalAttemptNs_ >= static_cast<int64_t>(cfg_.periodMs) * 1000000LL;
    bool attempted = false;
    const auto recover = [&]() {
        attempted = true;
        lastGlobalAttemptNs_ = now;
        // 先验局部搜索失败必须退回全图，不能被过期先验永久困住。
        const bool ok = recoverGlobal(g, prior, out) ||
            (cfg_.searchRadiusM > 0.0 && prior && recoverGlobal(g, nullptr, out));
        forceGlobal_ = false;
        if (ok) lastGlobalSuccessNs_ = now;
        return ok;
    };
    if (globalDue && recover()) {
        prevGray_ = g.clone();
        return true;
    }
    const bool trackFresh = lastGlobalSuccessNs_ >= 0 &&
        now - lastGlobalSuccessNs_ <= static_cast<int64_t>(cfg_.maxTrackAgeMs) * 1000000LL;
    if (cfg_.tracking && seeded_ && trackFresh && trackFrame(g, out)) {
        prevGray_ = g.clone();
        return true;
    }
    seeded_ = false;
    forceGlobal_ = true;
    // 跟踪失效当帧就尝试重定位，不再因旧的 globalDue 值推迟到下一帧。
    if (!attempted && recover()) {
        prevGray_ = g.clone();
        return true;
    }
    prevGray_ = g.clone();
    return false;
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

// 标签布局给出已知世界坐标；不在布局中的检测 ID 会被忽略，不参与 PnP。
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
    reset();
    VLOG_INFO(kTag, "aruco backend ready, %zu tags", tags_.size());
    return true;
}

// 标签后端没有光流：周期未到直接返回 false；检测到已知标签后用其角点共同估计相机。
bool ArucoLocalizer::process(const cv::Mat& gray, const Pose2D*, LocalizationResult& out,
                             int64_t stampNs) {
    out = {};
    if (!configured_ || tags_.empty()) return false;

    const int64_t now = stampNs >= 0 ? stampNs : processingTimeNs();
    if (lastRunNs_ >= 0 && now >= lastRunNs_ && periodMs_ > 0 &&
        now - lastRunNs_ < static_cast<int64_t>(periodMs_) * 1000000LL) return false;
    lastRunNs_ = now;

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
    // 优先 SQPNP，仅在它返回 false 时尝试 ITERATIVE；之后以角点重投影 RMS 验证结果。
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
    if (!out.pose.valid) return false;
    // 此后端 inliers/goodMatches 记录参与的标签个数；图案后端则记录点数，含义不能混用。
    out.inliers = static_cast<int>(objPts.size() / 4);
    out.goodMatches = out.inliers;
    out.reprojRmsPx = rms;
    out.tracked = false;
    out.backend = name();
    out.confidence = clamp01(0.6 * clamp01(out.inliers / 3.0) +
                             0.4 * clamp01(1.0 - rms / 3.0));
    return true;
}

// none 表示禁用定位并返回空指针；未知名称会走图案后端，须由上层先校验名称。
std::unique_ptr<ILocalizer> makeLocalizer(const std::string& backend) {
    if (backend == "aruco") return std::make_unique<ArucoLocalizer>();
    if (backend == "none") return nullptr;
    return std::make_unique<FloorPatternLocalizer>();
}

}  // namespace vision
