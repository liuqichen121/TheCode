/**
 * 合成场景公共接口与逐帧渲染参数。
 * 【职责与使用流程】
 *   1. SyntheticOptions 描述干扰、相机高度/俯角、场地与椭圆目标；距离用米、pitchDeg 用度。
 *   2. build 创建随机图案，buildFromImage 复用外部正射图；render 按已知位姿输出 BGR 和灰度画面。
 *   3. projectPoint 使用理想针孔投影，writeSyntheticMap 保存纹理；syntheticOptions 从配置组装参数。
 *   4. scriptedPose 将运行秒数转换成闭合矩形路线位姿，转角处航向瞬时改变，不含运动学求解。
 *   5. 输出用于演示和测试；没有三维物理仿真，畸变需实拍验证；目标 x<0 是不绘制哨兵值。
 * 【接口与实现】
 *   本文件声明共享类型和接口；具体算法见同名 cpp（Log 为头文件内实现）。
 */

#pragma once

#include <opencv2/core.hpp>

#include <cstdint>
#include <string>

#include "Geometry.h"
#include "VisionConfig.h"

namespace vision {

struct SyntheticOptions {
    int seed = 0;
    int occluders = 0;
    double blurSigma = 1.0;
    double noiseSigma = 2.0;
    double lightGradient = 0.3;
    double cameraHeightM = 0.5;
    double pitchDeg = 35.0;
    double fieldWidthM = 3.2;
    double fieldHeightM = 2.4;
    /// 目标（玩偶）在场地中的位置；x<0 表示不画
    cv::Point2d targetGround{-1.0, -1.0};
    double targetRadiusM = 0.04;
    double targetCenterHeightM = 0.06;  ///< 与 ledger.targetHeightM 对齐
    cv::Scalar targetBgr{40, 60, 200};
};

/// 合成"印刷地面 + 透视视角"，用于无摄像头条件下自测与演示。
class SyntheticScene {
public:
    bool build(int seed, cv::Size mapSize);
    /// 直接使用已有地图图像（测试 ArUco / 模板后端时用）
    bool buildFromImage(const cv::Mat& bgr);
    /// 生成一帧：scene 输出 BGR，gray 输出灰度。
    bool render(const Pose2D& pose, const CameraIntrinsics& cam, cv::Size outSize,
                const SyntheticOptions& opt, cv::Mat& scene, cv::Mat& gray) const;

    const cv::Mat& texture() const { return texture_; }
    cv::Size mapSize() const { return texture_.size(); }

    /// 理想针孔投影，不应用镜头畸变；相机后方点返回 false，图外点仍可成功。
    static bool projectPoint(const cv::Point3d& world, const CameraPose& cam,
                             const CameraIntrinsics& camIntr, cv::Point2d& uv);

private:
    cv::Mat texture_;
};

/// 生成一张合成"印刷地面"地图并写盘（供无实拍地图时跑通链路）。
bool writeSyntheticMap(const std::string& path, int seed = 7,
                       cv::Size mapSize = cv::Size(1600, 1200));

/// 将 JSON 场景配置转换成逐帧渲染参数，供演示和测试共用。
SyntheticOptions syntheticOptions(const VisionConfig& cfg, int frame);

/// 按秒推进、始终位于场内的闭合矩形路线；不模拟车辆转弯动力学。
Pose2D scriptedPose(double elapsedSeconds, const SyntheticConfig& cfg,
                    double fieldWidthM, double fieldHeightM);

}  // namespace vision
