/**
 * 坐标、相机参数与几何公共接口。
 * 【职责与使用流程】
 *   1. Pose2D 是场地米制位置和弧度 yaw；CameraPose 满足 p_cam=R*p_world+t。
 *   2. CameraIntrinsics 存储像素焦距/主点及 dist=[k1,k2,p1,p2,k3]；GroundMapper 管理地图比例。
 *   3. 调用顺序：地图像素换算→单应恢复相机→取平面位姿；检测像素则经射线和平面求交得到场地点。
 *   4. 函数不读取配置文件；失败由 bool/valid 表示。相机方向不自动等于车辆方向。
 * 【接口与实现】
 *   本文件声明共享类型和接口；具体算法见同名 cpp（Log 为头文件内实现）。
 */

#pragma once

#include <opencv2/core.hpp>

#include <string>

namespace vision {

/// 场地平面坐标系：原点在地图左下角，x 向右，y 向地图上方，z 向上，单位米。
/// yaw 为相机光轴在场地平面上的投影方向，逆时针为正，规范化范围 [-pi, pi)。
struct Pose2D {
    double x = 0.0;       ///< 光心的场地 x 坐标（米）
    double y = 0.0;       ///< 光心的场地 y 坐标（米）
    double yaw = 0.0;     ///< 光轴水平投影与 +x 的夹角（弧度）
    bool valid = false;   ///< 默认构造不代表测量成功，使用前必须检查
};

/// 相机位姿（世界 -> 相机），p_cam = R * p_world + t。
struct CameraPose {
    cv::Matx33d R = cv::Matx33d::eye();
    cv::Vec3d t = {0.0, 0.0, 0.0};
    bool valid = false;
};

struct CameraIntrinsics {
    double fx = 537.0;
    double fy = 537.0;
    double cx = 640.0;
    double cy = 360.0;
    cv::Vec<double, 5> dist = {0.0, 0.0, 0.0, 0.0, 0.0};  ///< k1,k2,p1,p2,k3

    cv::Matx33d K() const;
    cv::Mat distCoeffs() const;
};

/// 地图像素 <-> 地面米的换算（地图行方向向下，地面 y 向上）。
struct GroundMapper {
    double metersPerPixel = 0.002;  ///< 地图 1 px 对应多少米
    double fieldHeightM = 2.4;      ///< 用于翻转行方向

    cv::Point2d mapPxToGround(double u, double v) const {
        return {u * metersPerPixel, fieldHeightM - v * metersPerPixel};
    }
    cv::Point2d groundToMapPx(double x, double y) const {
        return {x / metersPerPixel, (fieldHeightM - y) / metersPerPixel};
    }
    /// 地图像素 -> 地面米的 3x3 齐次矩阵
    cv::Matx33d planeMatrix() const;
};

double wrapPi(double angle);
double rad2deg(double rad);
double deg2rad(double deg);

/// 由单应（地图像素 -> 图像像素）解析出相机在地面坐标系中的位姿。
/// 输入必须是去畸变像素对应的单应；平面姿态还需上层验证残差和正深度。
/// 本层检查尺度、矩阵数值和光心高度；匹配点正深度仍由全局定位器检查。
/// 失败返回 false，poseOut.valid=false；不要使用失败后的其他输出字段。
bool poseFromPlaneHomography(const cv::Matx33d& H_mapPxToImage,
                             const CameraIntrinsics& cam,
                             const GroundMapper& mapper,
                             CameraPose& poseOut);

/// 由相机位姿取地面平面位姿（x, y, yaw）。
Pose2D pose2DFromCamera(const CameraPose& cam);

/// 相机光心 (R, t) 求世界坐标。
cv::Vec3d cameraCenter(const CameraPose& cam);

/// 像素 -> 场地点（与世界平面 z = planeZ 米求交，不必是 z=0 地面）。
/// 有畸变时先校正像素；平行射线、光心后方交点等情况返回 false，不写有效结果。
bool backProjectToPlane(const cv::Point2d& uv,
                        const CameraPose& cam,
                        const CameraIntrinsics& camIntr,
                        double planeZ,
                        cv::Point2d& groundOut);

std::string toString(const Pose2D& pose);

}  // namespace vision
