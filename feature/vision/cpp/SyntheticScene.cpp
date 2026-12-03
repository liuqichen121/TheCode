/*
    生成多边形、圆和线段构成的复杂地图
*/

#include "SyntheticScene.h"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <cmath>
#include <algorithm>
#include <random>

#include "Log.h"

namespace vision {
namespace {
constexpr const char* kTag = "synthetic";
}

bool SyntheticScene::build(int seed, cv::Size mapSize) {
    if (mapSize.width <= 0 || mapSize.height <= 0) return false;
    std::mt19937 rng(static_cast<unsigned>(seed) * 7919u + 13u);
    auto uni = [&](int lo, int hi) {
        return std::uniform_int_distribution<int>(lo, hi)(rng);
    };

    texture_ = cv::Mat(mapSize.height, mapSize.width, CV_8UC3, cv::Scalar(235, 235, 235));

    // 大量多边形与圆，模拟"复杂印刷背景"，保证 SIFT 特征充足且非周期
    for (int i = 0; i < 260; ++i) {
        std::vector<cv::Point> poly;
        poly.reserve(3);
        const int cx = uni(0, mapSize.width - 1);
        const int cy = uni(0, mapSize.height - 1);
        const int r = uni(20, 140);
        for (int k = 0; k < 3; ++k) {
            poly.emplace_back(cx + uni(-r, r), cy + uni(-r, r));
        }
        // 色相偏蓝绿（B 高、R 低），给红色目标留出辨识空间
        const cv::Scalar color(uni(120, 245), uni(60, 240), uni(0, 90));
        cv::fillPoly(texture_, std::vector<std::vector<cv::Point>>{poly}, color);
    }
    for (int i = 0; i < 220; ++i) {
        const cv::Point c(uni(0, mapSize.width - 1), uni(0, mapSize.height - 1));
        const int r = uni(6, 46);
        const cv::Scalar color(uni(100, 255), uni(40, 235), uni(0, 110));
        cv::circle(texture_, c, r, color, uni(-1, 3));
    }
    for (int i = 0; i < 120; ++i) {
        const cv::Point p1(uni(0, mapSize.width - 1), uni(0, mapSize.height - 1));
        const cv::Point p2(uni(0, mapSize.width - 1), uni(0, mapSize.height - 1));
        cv::line(texture_, p1, p2, cv::Scalar(uni(60, 240), uni(40, 220), uni(0, 100)),
                 uni(1, 4));
    }
    cv::GaussianBlur(texture_, texture_, cv::Size(0, 0), 0.8);
    VLOG_DEBUG(kTag, "floor texture %dx%d", texture_.cols, texture_.rows);
    return true;
}

namespace {

CameraPose makeCameraPose(const Pose2D& pose, double heightM, double pitchDeg) {
    const double yaw = pose.yaw;
    const double phi = deg2rad(pitchDeg);
    const cv::Vec3d zc(std::cos(phi) * std::cos(yaw), std::cos(phi) * std::sin(yaw),
                       -std::sin(phi));
    // 世界系 z 向上。相机右方向必须与前向组成右手系。
    const cv::Vec3d xc(std::sin(yaw), -std::cos(yaw), 0.0);
    const cv::Vec3d yc = zc.cross(xc);

    CameraPose cam;
    for (int i = 0; i < 3; ++i) {
        // 世界到相机矩阵：每一行是对应相机轴在世界系中的方向。
        cam.R(0, i) = xc[i];
        cam.R(1, i) = yc[i];
        cam.R(2, i) = zc[i];
    }
    const cv::Vec3d C(pose.x, pose.y, heightM);
    cam.t = -(cam.R * C);
    cam.valid = true;
    return cam;
}

// 遮挡只是图像中的圆形干扰，不是带深度/碰撞的三维物体。
void drawOccluders(cv::Mat& image, int count, cv::RNG& rng) {
    const int maxRadius = std::max(2, std::min(image.cols, image.rows) / 10);
    for (int i = 0; i < count; ++i) {
        const cv::Point center(rng.uniform(0, image.cols), rng.uniform(0, image.rows));
        const int radius = rng.uniform(2, maxRadius + 1);
        const cv::Scalar color(rng.uniform(120, 245), rng.uniform(60, 240), rng.uniform(0, 90));
        cv::circle(image, center, radius, color, -1);
    }
}

void drawTarget(cv::Mat& image, const CameraPose& camera, const CameraIntrinsics& intr,
                const SyntheticOptions& opt) {
    if (opt.targetGround.x < 0.0) return;
    const cv::Point3d center(opt.targetGround.x, opt.targetGround.y, opt.targetCenterHeightM);
    cv::Point2d uv;
    if (!SyntheticScene::projectPoint(center, camera, intr, uv)) return;
    const cv::Vec3d pc = camera.R * cv::Vec3d(center.x, center.y, center.z) + camera.t;
    // 用相机深度缩放屏幕代理图形；不是玩偶网格或真实三维模型。
    const double radius = intr.fx * opt.targetRadiusM / pc[2];
    if (!std::isfinite(radius) || radius <= 0.0) return;
    const int rx = static_cast<int>(std::clamp(radius, 2.0,
                                              2.0 * std::max(image.cols, image.rows)));
    const int ry = std::max(2, static_cast<int>(rx * 1.3));
    if (uv.x < -rx || uv.x > image.cols + rx || uv.y < -ry || uv.y > image.rows + ry) return;
    cv::ellipse(image, uv, {rx, ry}, 0, 0, 360, opt.targetBgr, -1, cv::LINE_AA);
    cv::ellipse(image, uv, {rx, ry}, 0, 0, 360, cv::Scalar(30, 30, 30), 1, cv::LINE_AA);
}

void applyImageEffects(cv::Mat& image, const SyntheticOptions& opt, cv::RNG& rng) {
    if (opt.lightGradient == 0.0 && opt.blurSigma == 0.0 && opt.noiseSigma == 0.0) return;
    cv::Mat pixels;
    image.convertTo(pixels, CV_32FC3);
    for (int row = 0; row < image.rows; ++row) {
        const double gain = 1.0 - opt.lightGradient * row / std::max(1, image.rows - 1);
        pixels.row(row) *= static_cast<float>(gain);
    }
    if (opt.blurSigma > 0.0) cv::GaussianBlur(pixels, pixels, {}, opt.blurSigma);
    if (opt.noiseSigma > 0.0) {
        cv::Mat noise(pixels.size(), pixels.type());
        // 使用场景自己的 RNG，不污染全局 OpenCV RNG；同种子能逐像素重现。
        rng.fill(noise, cv::RNG::NORMAL, 0.0, opt.noiseSigma);
        pixels += noise;
    }
    pixels.convertTo(image, CV_8UC3);
}

}  // namespace

bool SyntheticScene::buildFromImage(const cv::Mat& bgr) {
    if (bgr.empty()) return false;
    if (bgr.channels() == 3) {
        texture_ = bgr.clone();
    } else if (bgr.channels() == 1) {
        cv::cvtColor(bgr, texture_, cv::COLOR_GRAY2BGR);
    } else {
        return false;
    }
    return true;
}

bool SyntheticScene::projectPoint(const cv::Point3d& world, const CameraPose& cam,
                                  const CameraIntrinsics& camIntr, cv::Point2d& uv) {
    if (!cam.valid) return false;
    const cv::Vec3d p(world.x, world.y, world.z);
    const cv::Vec3d pc = cam.R * p + cam.t;
    if (!cv::checkRange(cv::Mat(pc)) || pc[2] <= 1e-6) return false;
    const double u = camIntr.fx * pc[0] / pc[2] + camIntr.cx;
    const double v = camIntr.fy * pc[1] / pc[2] + camIntr.cy;
    uv = {u, v};
    return true;
}

bool SyntheticScene::render(const Pose2D& pose, const CameraIntrinsics& camIntr, cv::Size outSize,
                            const SyntheticOptions& opt, cv::Mat& scene, cv::Mat& gray) const {
    scene.release();
    gray.release();
    if (texture_.empty() || !pose.valid || outSize.width <= 0 || outSize.height <= 0 ||
        !(opt.fieldWidthM > 0.0 && opt.fieldHeightM > 0.0 && opt.cameraHeightM > 0.0) ||
        !(opt.pitchDeg > 0.0 && opt.pitchDeg < 90.0)) return false;
    // 当前是理想针孔场景，不伪装成具有真实镜头畸变的渲染器。
    if (cv::norm(camIntr.dist) > 0.0) return false;
    const CameraPose cam = makeCameraPose(pose, opt.cameraHeightM, opt.pitchDeg);

    // 地图 px -> 地面米（行翻转），再与 [r1 r2 t] 组合
    const double mpp = opt.fieldWidthM / static_cast<double>(texture_.cols);
    const double fieldH = opt.fieldHeightM;
    const cv::Matx33d Tmap(mpp, 0.0, 0.0, 0.0, -mpp, fieldH, 0.0, 0.0, 1.0);
    const cv::Matx33d H = camIntr.K() *
                          cv::Matx33d(cam.R(0, 0), cam.R(0, 1), cam.t[0],
                                      cam.R(1, 0), cam.R(1, 1), cam.t[1],
                                      cam.R(2, 0), cam.R(2, 1), cam.t[2]) *
                          Tmap;

    cv::warpPerspective(texture_, scene, cv::Mat(H), outSize, cv::INTER_LINEAR,
                        cv::BORDER_CONSTANT, cv::Scalar(150, 150, 150));
    // 单应本身不会排除相机后方的平面；广视角时必须遮掉地平线上方的伪地面。
    // 当前合成相机无横滚，射线的世界 z 分量只取决于图像行。
    for (int row = 0; row < scene.rows; ++row) {
        const double directionZ = cam.R(1, 2) * (row - camIntr.cy) / camIntr.fy + cam.R(2, 2);
        if (directionZ >= -1e-8) scene.row(row).setTo(cv::Scalar(150, 150, 150));
    }

    cv::RNG rng(static_cast<uint64_t>(static_cast<unsigned>(opt.seed)) * 131u + 7u);
    drawTarget(scene, cam, camIntr, opt);
    drawOccluders(scene, opt.occluders, rng);  // 后画遮挡，使遮挡确实可以覆盖目标。
    applyImageEffects(scene, opt, rng);
    cv::cvtColor(scene, gray, cv::COLOR_BGR2GRAY);
    return true;
}

bool writeSyntheticMap(const std::string& path, int seed, cv::Size mapSize) {
    SyntheticScene scene;
    if (!scene.build(seed, mapSize)) return false;
    return cv::imwrite(path, scene.texture());
}

SyntheticOptions syntheticOptions(const VisionConfig& cfg, int frame) {
    const auto& source = cfg.synthetic;
    SyntheticOptions opt;
    opt.seed = static_cast<int>((static_cast<unsigned>(source.seed) +
                                static_cast<unsigned>(frame)) & 0x7fffffffU);
    opt.occluders = source.occluders;
    opt.blurSigma = source.blurSigma;
    opt.noiseSigma = source.noiseSigma;
    opt.lightGradient = source.lightGradient;
    opt.cameraHeightM = cfg.localizer.cameraHeightM;
    opt.pitchDeg = source.pitchDeg;
    opt.fieldWidthM = cfg.localizer.fieldWidthM;
    opt.fieldHeightM = cfg.localizer.fieldHeightM;
    opt.targetGround = source.targetEnabled ? source.targetGround : cv::Point2d(-1.0, -1.0);
    opt.targetRadiusM = source.targetRadiusM;
    opt.targetCenterHeightM = source.targetCenterHeightM;
    opt.targetBgr = source.targetBgr;
    return opt;
}

Pose2D scriptedPose(double elapsedSeconds, const SyntheticConfig& cfg,
                    double fieldWidthM, double fieldHeightM) {
    const double margin = cfg.routeMarginM;
    const double width = fieldWidthM - 2.0 * margin;
    const double height = fieldHeightM - 2.0 * margin;
    if (!(width > 0.0 && height > 0.0) || !std::isfinite(elapsedSeconds) ||
        elapsedSeconds < 0.0 || !std::isfinite(cfg.speedMps) || cfg.speedMps < 0.0) return {};
    double s = std::fmod(elapsedSeconds * cfg.speedMps, 2.0 * (width + height));
    if (s < height) return {margin, margin + s, deg2rad(90.0), true};
    s -= height;
    if (s < width) return {margin + s, fieldHeightM - margin, 0.0, true};
    s -= width;
    if (s < height) return {fieldWidthM - margin, fieldHeightM - margin - s,
                            deg2rad(-90.0), true};
    s -= height;
    return {fieldWidthM - margin - s, margin, deg2rad(180.0), true};
}

}  // namespace vision
