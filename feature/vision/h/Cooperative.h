/**
 * 双车距离约束的纯计算接口：输入两车视觉位姿、同一时间轴上的测距和传感器安装偏移。
 * 先检查有效性、时间同步、置信度及残差，再沿两车连线做一次加权距离校正。
 * 输出独立的协同位姿，不覆盖视觉跟踪状态，不推断单个距离无法确定的航向或失踪车辆位置。
 * confidence 是启发式质量权重；sigmaM 才是距离噪声尺度，不把质量分当作统计概率。
 */
#pragma once
#include "Geometry.h"
#include <cstdint>
#include <string>
namespace vision {
struct VehicleObservation {
    Pose2D pose;
    int64_t stampNs = -1;
    double confidence = 0;
    // 相对相机光心的测距天线位置：x向前、y向左，z为世界向上；随yaw旋转水平偏移。
    cv::Vec3d rangeOffset{0,0,0};
    double cameraHeightM = .2;
};
struct RangeObservation {
    int64_t stampNs = -1;
    double distanceM = 0;
    double confidence = .5; // 未提供时采用保守权重
    double sigmaM = .10;
    bool slant = true;     // true=三维斜距，false=水平距离
};
struct CooperativeOptions {
    int maxSkewMs = 150;
    double visualSigmaM = .03;
    double maxResidualM = .5;
    double maxCorrectionM = .15;
};
struct CooperativeResult {
    bool applied = false;
    std::string status;
    Pose2D first, second;
    double predictedM = 0, residualM = 0;
};
CooperativeResult constrainDistance(const VehicleObservation& first,
    const VehicleObservation& second, const RangeObservation& range,
    const CooperativeOptions& options = {});
// 主车集中运算入口：fleet配置文件，可选 --max-frames N（每车）；异常交由main统一报告。
int runFleet(int argc, char** argv);
}
