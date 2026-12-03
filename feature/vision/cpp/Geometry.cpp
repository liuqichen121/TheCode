#include "Geometry.h"

#include <opencv2/calib3d.hpp>
#include <opencv2/imgproc.hpp>

#include <cmath>
#include <cstdio>

namespace vision {
namespace {
constexpr double kPi = 3.14159265358979323846;
}

cv::Matx33d CameraIntrinsics::K() const {
    return cv::Matx33d(fx, 0.0, cx, 0.0, fy, cy, 0.0, 0.0, 1.0);
}

cv::Mat CameraIntrinsics::distCoeffs() const {
    cv::Mat m(1, 5, CV_64F);
    for (int i = 0; i < 5; ++i) m.at<double>(0, i) = dist[i];
    return m;
}

cv::Matx33d GroundMapper::planeMatrix() const {
    return cv::Matx33d(metersPerPixel, 0.0, 0.0,
                       0.0, -metersPerPixel, fieldHeightM,
                       0.0, 0.0, 1.0);
}

double wrapPi(double angle) {
    double a = std::fmod(angle + kPi, 2.0 * kPi);
    if (a < 0.0) a += 2.0 * kPi;
    return a - kPi;
}

double rad2deg(double rad) { return rad * 180.0 / kPi; }
double deg2rad(double deg) { return deg * kPi / 180.0; }

namespace {

/// 最小奇异值修正，保证 R 为旋转矩阵。
cv::Matx33d orthonormalize(const cv::Matx33d& R) {
    cv::SVD svd{cv::Mat(R)};
    cv::Matx33d U, Vt;
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            U(r, c) = svd.u.at<double>(r, c);
            Vt(r, c) = svd.vt.at<double>(r, c);
        }
    }
    cv::Matx33d correction = cv::Matx33d::eye();
    correction(2, 2) = cv::determinant(U * Vt) < 0.0 ? -1.0 : 1.0;
    return U * correction * Vt;
}

cv::Matx33d invert33(const cv::Matx33d& m) {
    return m.inv();
}

}  // namespace

bool poseFromPlaneHomography(const cv::Matx33d& H_mapPxToImage,
                             const CameraIntrinsics& cam,
                             const GroundMapper& mapper,
                             CameraPose& poseOut) {
    poseOut.valid = false;
    if (!(cam.fx > 0.0 && cam.fy > 0.0 && mapper.metersPerPixel > 0.0)) return false;

    // A = K^-1 * H * T_map^-1 ；列为 [r1 r2 t] 的尺度化版本
    const cv::Matx33d A = invert33(cam.K()) * H_mapPxToImage * invert33(mapper.planeMatrix());
    if (!cv::checkRange(cv::Mat(A))) return false;

    cv::Vec3d a1(A(0, 0), A(1, 0), A(2, 0));
    cv::Vec3d a2(A(0, 1), A(1, 1), A(2, 1));
    cv::Vec3d a3(A(0, 2), A(1, 2), A(2, 2));

    const double n1 = cv::norm(a1);
    const double n2 = cv::norm(a2);
    if (n1 < 1e-9 || n2 < 1e-9) return false;

    const double scale = 2.0 / (n1 + n2);
    cv::Vec3d r1 = a1 * scale;
    cv::Vec3d r2 = a2 * scale;
    cv::Vec3d t = a3 * scale;

    cv::Matx33d R;
    cv::Vec3d r3 = r1.cross(r2);
    for (int i = 0; i < 3; ++i) {
        R(i, 0) = r1[i];
        R(i, 1) = r2[i];
        R(i, 2) = r3[i];
    }
    R = orthonormalize(R);

    // H 与 -H 表示同一个投影；先按相机位于地面上方消除符号。
    // 可见点的正深度由定位器检查，不能由相机高度单独保证。
    cv::Vec3d C = -(R.t() * t);
    if (C[2] <= 0.0) {
        for (int i = 0; i < 3; ++i) {
            R(i, 0) = -R(i, 0);
            R(i, 1) = -R(i, 1);
        }
        t = -t;
        C = -(R.t() * t);
    }
    if (C[2] <= 0.0) return false;

    poseOut.R = R;
    poseOut.t = t;
    poseOut.valid = true;
    return true;
}

Pose2D pose2DFromCamera(const CameraPose& cam) {
    Pose2D out;
    if (!cam.valid) return out;
    const cv::Vec3d C = cameraCenter(cam);
    // R 是世界到相机变换；世界系光轴是 R^T * e_z，即 R 的第三行。
    const cv::Vec3d forward(cam.R(2, 0), cam.R(2, 1), cam.R(2, 2));
    if (!cv::checkRange(cv::Mat(C)) || std::hypot(forward[0], forward[1]) < 1e-8)
        return out;
    out.x = C[0];
    out.y = C[1];
    out.yaw = wrapPi(std::atan2(forward[1], forward[0]));
    out.valid = true;
    return out;
}

cv::Vec3d cameraCenter(const CameraPose& cam) { return -(cam.R.t() * cam.t); }

bool backProjectToPlane(const cv::Point2d& uv,
                        const CameraPose& cam,
                        const CameraIntrinsics& camIntr,
                        double planeZ,
                        cv::Point2d& groundOut) {
    if (!cam.valid || !(camIntr.fx > 0.0 && camIntr.fy > 0.0) ||
        !std::isfinite(uv.x) || !std::isfinite(uv.y) || !std::isfinite(planeZ)) return false;

    cv::Vec3d dCam((uv.x - camIntr.cx) / camIntr.fx, (uv.y - camIntr.cy) / camIntr.fy, 1.0);
    if (cv::norm(camIntr.dist) > 0.0) {
        std::vector<cv::Point2d> normalized;
        cv::undistortPoints(std::vector<cv::Point2d>{uv}, normalized, camIntr.K(),
                            camIntr.distCoeffs());
        dCam = {normalized[0].x, normalized[0].y, 1.0};
    }
    cv::Vec3d dWorld = cam.R.t() * dCam;  // 世界系方向（未归一化）

    const cv::Vec3d C = cameraCenter(cam);
    if (std::abs(dWorld[2]) < 1e-9) return false;
    const double lambda = (planeZ - C[2]) / dWorld[2];
    if (lambda <= 0.0) return false;

    const cv::Vec3d P = C + dWorld * lambda;
    if (!cv::checkRange(cv::Mat(P))) return false;
    groundOut = {P[0], P[1]};
    return true;
}

std::string toString(const Pose2D& pose) {
    char buf[128];
    std::snprintf(buf, sizeof(buf), "(%.4f, %.4f, %.2f deg)%s", pose.x, pose.y,
                  rad2deg(pose.yaw), pose.valid ? "" : " [invalid]");
    return std::string(buf);
}

}  // namespace vision
