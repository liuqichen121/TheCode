#include "SyntheticScene.h"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <cmath>
#include <random>

#include "Log.h"

namespace vision {
namespace {
constexpr const char* kTag = "synthetic";
constexpr double kPi = 3.14159265358979323846;
}

bool SyntheticScene::build(int seed, cv::Size mapSize) {
    std::mt19937 rng(static_cast<unsigned>(seed) * 7919u + 13u);
    auto uni = [&](int lo, int hi) {
        return std::uniform_int_distribution<int>(lo, hi)(rng);
    };

    texture_ = cv::Mat(mapSize.height, mapSize.width, CV_8UC3, cv::Scalar(235, 235, 235));

    // 大量多边形与圆，模拟"复杂印刷背景"，保证 SIFT 特征充足且非周期
    for (int i = 0; i < 260; ++i) {
        std::vector<cv::Point> poly;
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
    const cv::Vec3d xc(-std::sin(yaw), std::cos(yaw), 0.0);
    const cv::Vec3d yc = zc.cross(xc);

    CameraPose cam;
    for (int i = 0; i < 3; ++i) {
        cam.R(i, 0) = xc[i];
        cam.R(i, 1) = yc[i];
        cam.R(i, 2) = zc[i];
    }
    const cv::Vec3d C(pose.x, pose.y, heightM);
    cam.t = -(cam.R * C);
    cam.valid = true;
    return cam;
}

}  // namespace

bool SyntheticScene::buildFromImage(const cv::Mat& bgr) {
    if (bgr.empty()) return false;
    if (bgr.channels() == 3) {
        texture_ = bgr.clone();
    } else {
        cv::cvtColor(bgr, texture_, cv::COLOR_GRAY2BGR);
    }
    return true;
}

bool SyntheticScene::projectPoint(const cv::Point3d& world, const CameraPose& cam,
                                  const CameraIntrinsics& camIntr, cv::Point2d& uv) {
    if (!cam.valid) return false;
    const cv::Vec3d p(world.x, world.y, world.z);
    const cv::Vec3d pc = cam.R * p + cam.t;
    if (pc[2] <= 1e-6) return false;
    const double u = camIntr.fx * pc[0] / pc[2] + camIntr.cx;
    const double v = camIntr.fy * pc[1] / pc[2] + camIntr.cy;
    uv = {u, v};
    return true;
}

bool SyntheticScene::render(const Pose2D& pose, const CameraIntrinsics& camIntr, cv::Size outSize,
                            const SyntheticOptions& opt, cv::Mat& scene, cv::Mat& gray) const {
    if (texture_.empty()) return false;

    const double pitch = opt.pitchDeg > 0.0
                             ? opt.pitchDeg
                             : rad2deg(std::atan2(opt.cameraHeightM, 1.2));
    const CameraPose cam = makeCameraPose(pose, opt.cameraHeightM, pitch);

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

    std::mt19937 rng(static_cast<unsigned>(opt.seed) * 131u + 7u);
    auto uni = [&](int lo, int hi) {
        return std::uniform_int_distribution<int>(lo, hi)(rng);
    };

    // 遮挡物（模拟玩偶/杂物挡住地面图案）
    for (int i = 0; i < opt.occluders; ++i) {
        const int u = uni(120, std::max(121, outSize.width - 120));
        const int v = uni(outSize.height / 2, std::max(outSize.height / 2 + 1, outSize.height - 60));
        const int r = uni(26, 70);
        cv::circle(scene, {u, v}, r, cv::Scalar(uni(120, 245), uni(60, 240), uni(0, 90)), -1);
    }

    // 目标（玩偶）：以地面点为中心画一个带渐变的椭球
    if (opt.targetGround.x >= 0.0) {
        cv::Point2d uv;
        if (projectPoint({opt.targetGround.x, opt.targetGround.y, opt.targetCenterHeightM}, cam,
                         camIntr,
                         uv)) {
            const cv::Vec3d C = cameraCenter(cam);
            const double dist = std::hypot(C[0] - opt.targetGround.x, C[1] - opt.targetGround.y);
            const int rx = std::max(3, static_cast<int>(camIntr.fx * opt.targetRadiusM / dist));
            const int ry = static_cast<int>(rx * 1.3);
            cv::ellipse(scene, uv, {rx, ry}, 0, 0, 360, opt.targetBgr, -1, cv::LINE_AA);
            cv::ellipse(scene, uv, {rx, ry}, 0, 0, 360, cv::Scalar(30, 30, 30), 1, cv::LINE_AA);
        }
    }

    // 亮度梯度 / 模糊 / 噪声都作用在彩色图上，避免把颜色信息抹掉
    cv::Mat sceneF;
    scene.convertTo(sceneF, CV_32FC3);
    const double grad = opt.lightGradient;
    for (int r = 0; r < outSize.height; ++r) {
        const double k = 1.0 - grad * static_cast<double>(r) / std::max(1, outSize.height - 1);
        sceneF.row(r) *= static_cast<float>(k);
    }
    if (opt.blurSigma > 0.01) {
        cv::GaussianBlur(sceneF, sceneF, cv::Size(0, 0), opt.blurSigma);
    }
    if (opt.noiseSigma > 0.01) {
        cv::Mat noise(sceneF.size(), CV_32FC3);
        cv::randn(noise, 0.0, opt.noiseSigma);
        sceneF += noise;
    }
    sceneF.convertTo(scene, CV_8UC3);
    cv::cvtColor(scene, gray, cv::COLOR_BGR2GRAY);
    return true;
}

bool writeSyntheticMap(const std::string& path, int seed, cv::Size mapSize) {
    SyntheticScene scene;
    if (!scene.build(seed, mapSize)) return false;
    return cv::imwrite(path, scene.texture());
}

Pose2D scriptedPose(int frame, double stepM, double speedFrame) {
    const double s = static_cast<double>(frame) * stepM * speedFrame;
    const double x0 = 0.6, x1 = 2.6;
    const double segLen = x1 - x0;
    const double phase = std::fmod(s, 2.0 * segLen);
    const int row = static_cast<int>(s / (2.0 * segLen));
    const bool forward = phase < segLen;

    Pose2D pose;
    pose.x = forward ? x0 + phase : x1 - (phase - segLen);
    pose.y = 0.6 + 0.6 * row;
    pose.yaw = forward ? 0.0 : kPi;
    pose.valid = true;
    return pose;
}

}  // namespace vision
