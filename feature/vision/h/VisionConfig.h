#pragma once

#include <opencv2/core.hpp>

#include <string>
#include <vector>

#include "Geometry.h"

namespace vision {

/// 单条 HSV 门限（OpenCV 约定：H in [0,180], S/V in [0,255]）。
struct HsvRange {
    int hmin = 0;
    int hmax = 180;
    int smin = 0;
    int vmin = 0;
};

/// 相机配置。fx/fy/cx/cy 未标定时用分辨率与水平视场角估算。
struct CameraConfig {
    int index = 0;
    int width = 1280;
    int height = 720;
    int fps = 30;
    CameraIntrinsics intrinsics;
    bool useFile = false;
    std::string file;
    double hfovDeg = 100.0;  ///< 仅当 fx<=0 时用于估算内参
};

/// 定位模块配置。
struct LocalizerConfig {
    std::string backend = "floor_pattern";  ///< floor_pattern | aruco | none
    std::string mapImage;                   ///< 印刷背景图纸（灰度读取）
    double fieldWidthM = 3.2;
    double fieldHeightM = 2.4;
    double cameraHeightM = 0.5;             ///< 标定值，用于几何校验
    double heightToleranceM = 0.14;
    double searchRadiusM = -1.0;            ///< >0 时只在先验附近搜索（跟踪态兜底）
    int siftFeatures = 6000;
    double ratio = 0.80;
    double ransacPx = 3.0;
    int minInliers = 15;
    int maxHypotheses = 6;
    bool tracking = true;
    int minTrackPoints = 12;
    int reseedPoints = 40;
    int periodMs = 200;                     ///< 全局重定位节流（光流跟踪不受限）
};

/// ArUco 备用后端配置：场地平面标签。
struct ArucoConfig {
    std::string dictionary = "DICT_4X4_50";
    double tagSizeM = 0.20;
    /// 每个标签的场地坐标：id,x,y,yaw_deg（扁平常量数组，每 4 个一组）
    std::vector<double> layout;
};

/// 目标识别配置。
struct DetectorConfig {
    std::string backend = "color";  ///< color | template | none
    int periodMs = 100;
    std::string label = "target";
    double minAreaPx = 300.0;
    double maxAreaPx = 200000.0;
    /// 扁平 HSV 门限：hmin,hmax,smin,vmin 每 4 个一组
    std::vector<int> hsv;
    std::string templateImage;
    double templateMinInliers = 12;
};

/// 多帧目标账本：把检测结果投影到场地坐标并跨帧合并。
struct LedgerConfig {
    bool enabled = true;
    double mergeRadiusM = 0.10;
    int minVotes = 2;
    double targetHeightM = 0.06;  ///< 目标中心离地高度，用于反投影
    int maxMissFrames = 30;
};

/// 结果发放。端口信息未定，默认只输出到 stdout，UDP 关闭。
struct PublisherConfig {
    bool toStdout = true;
    std::string file;
    std::string udpHost = "127.0.0.1";
    int udpPort = 0;  ///< 0 表示不启用 UDP
};

struct RuntimeConfig {
    int maxFrames = 0;  ///< 0 表示不限
    int verbose = 1;    ///< 0 静默, 1 常规, 2 调试
    std::string dumpDir;
    std::string source;  ///< 覆盖相机配置：索引/路径/synthetic
};

struct VisionConfig {
    CameraConfig camera;
    LocalizerConfig localizer;
    ArucoConfig aruco;
    DetectorConfig detector;
    LedgerConfig ledger;
    PublisherConfig publisher;
    RuntimeConfig runtime;
};

/// 读取 JSON 配置；文件不存在时返回默认配置并设置 warning。
VisionConfig loadVisionConfig(const std::string& path, std::string& warning);
VisionConfig defaultVisionConfig();

/// 由分辨率和水平视场角估算内参（标定值缺失时的兜底）。
CameraIntrinsics estimateIntrinsics(int width, int height, double hfovDeg);

}  // namespace vision
