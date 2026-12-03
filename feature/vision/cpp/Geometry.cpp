/**
 * 坐标与投影计算：为定位恢复和目标落点计算提供共同的几何规则。
 * 【输入参数】
 *   不直接读取 JSON；调用方传入内参 K、畸变系数、单应矩阵 H、地图米/像素比例、
 *   世界到相机的 R/t，以及像素点 uv 和待求交平面高度 planeZ。
 * 【坐标约定】
 *   场地原点在地图左下角，x 向右、y 向上、z 离地向上，距离用米。
 *   图像 u 向右、v 向下；相机 x 向右、y 向下、z 向前；yaw 在内部用弧度。
 * 【实现步骤】
 *   1. GroundMapper 将地图行方向翻转，建立地图像素到场地米制坐标的变换。
 *   2. 从 H 消去内参与地图比例，恢复旋转列和位移；用 SVD 修正旋转正交性，
 *      结合相机位于地面上方的条件选择符号，交给定位器继续验证物理解。
 *   3. 由 C=-R^T*t 求光心位置，以光轴的水平投影求 yaw。
 *   4. 反投影时先去除像素畸变，再把射线转到世界系，与指定高度的平面求交。
 * 【提供结果】
 *   输出 CameraPose、Pose2D 或场地点；退化、射线朝后、无有效输入时返回 false/无效位姿。
 * 【使用限制】
 *   单应恢复依赖平面场景；yaw 是相机方向，需外参标定才能转换成车辆方向。
 *   检测框中心与固定高度平面的交点仅为目标位置估计，不能直接保证机械抓取精度。
 */

#include "Geometry.h"

#include <opencv2/calib3d.hpp>
#include <opencv2/imgproc.hpp>

#include <cmath>
#include <cstdio>

namespace vision {
namespace {
constexpr double kPi = 3.14159265358979323846;
}

// 构造零斜切项的标准内参矩阵；fx/fy/cx/cy 均以当前处理分辨率的像素为单位。
cv::Matx33d CameraIntrinsics::K() const {
    return cv::Matx33d(fx, 0.0, cx, 0.0, fy, cy, 0.0, 0.0, 1.0);
}

cv::Mat CameraIntrinsics::distCoeffs() const {
    cv::Mat m(1, 5, CV_64F);
    for (int i = 0; i < 5; ++i) m.at<double>(0, i) = dist[i];
    return m;
}

// 地图左上角 (0,0) 对应场地 (0,fieldHeightM)，负比例项负责把向下的 v 变成向上的 y。
cv::Matx33d GroundMapper::planeMatrix() const {
    return cv::Matx33d(metersPerPixel, 0.0, 0.0,
                       0.0, -metersPerPixel, fieldHeightM,
                       0.0, 0.0, 1.0);
}

// 先平移再取模，处理 C++ fmod 对负数的结果；最终统一到 [-pi, pi)。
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

// 输入 H 需要来自已去畸变像素；输出是世界→相机变换，不是相机在世界中的直接平移。
// 先使 valid=false，调用者必须检查返回值，不能把失败后遗留的 R/t 当成有效结果。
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

    // H 仅在比例意义下确定；用前两列平均长度恢复尺度，再由叉乘构造第三轴。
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
    // 世界射线 C+lambda*d 的 z 必须等于 planeZ；lambda<=0 表示交点在光心后方，应舍弃。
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
