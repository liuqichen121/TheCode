/**
 * 配置读取与启动前校验：把 JSON 配置转换成各模块可直接使用的 VisionConfig。
 * 【输入参数】
 *   camera：视频源、分辨率、帧率、HFOV、标定内参及畸变；localizer：地图、场地尺寸、
 *   特征匹配与跟踪阈值；aruco：标签布局；detector：颜色或模板检测参数；
 *   ledger：跨帧合并参数；publisher：输出目的地；runtime：运行和保存参数；
 *   synthetic：合成场景、干扰、运动路线与目标参数；gazebo：相机话题与等待超时。
 *   路径按进程工作目录解释。
 * 【实现步骤】
 *   1. defaultVisionConfig 创建默认值，并按 HFOV 估算内参、设置红色 HSV 门限。
 *   2. loadVisionConfig 用 OpenCV FileStorage 读取各组字段：缺失字段保留默认值，
 *      已提供但类型错误的字段抛异常；显式内参 fx/fy/cx/cy 必须同时给全。
 *   3. 有完整标定内参时读取 dist；无标定时给出 warning，估算值只适合初步调试。
 *   4. 调用方应用命令行覆盖后，再调用 validateVisionConfig 检查范围及参数关系。
 * 【提供结果】
 *   返回 VisionConfig；warning 表示可继续运行的提示；读取错误抛异常；
 *   语义校验返回 bool，并通过 err 给出首个错误。本文件不打开相机、不执行定位。
 * 【阅读提示】
 *   先看 defaultVisionConfig，再按 loadVisionConfig 的配置分组阅读，最后看校验函数。
 *   距离通常用米、图像尺寸用像素、周期用毫秒；角度单位由字段 Deg 后缀区分。
 */

#include "VisionConfig.h"

#include <opencv2/core.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <limits>

#include "Log.h"

namespace vision {
namespace {

constexpr const char* kTag = "config";

// 统一读取约定：字段不存在才用默认值；字段存在但类型错误就拒绝，避免错误配置悄悄生效。
// 浮点字段还要求有限值，防止 NaN/Inf 进入后续矩阵运算。
double readDouble(const cv::FileNode& node, const char* key, double fallback) {
    if (node.empty()) return fallback;
    const cv::FileNode n = node[key];
    if (n.empty()) return fallback;
    if (!(n.isReal() || n.isInt()) || !std::isfinite(n.real()))
        throw std::invalid_argument(std::string(key) + " 必须是有限数值");
    return n.real();
}

// 不能直接强制转换：1.5 不应静默变成 1，超出 int 范围也必须在转换前拒绝。
int readInt(const cv::FileNode& node, const char* key, int fallback) {
    if (node.empty()) return fallback;
    const cv::FileNode n = node[key];
    if (n.empty()) return fallback;
    if (!(n.isReal() || n.isInt()) || !std::isfinite(n.real()) ||
        n.real() < std::numeric_limits<int>::min() || n.real() > std::numeric_limits<int>::max() ||
        std::trunc(n.real()) != n.real())
        throw std::invalid_argument(std::string(key) + " 必须是 int 范围内的整数");
    return static_cast<int>(std::lround(n.real()));
}

// 兼容 OpenCV FileStorage 的布尔表示，接受 true/false、1/0 对应的字符串或数值。
bool readBool(const cv::FileNode& node, const char* key, bool fallback) {
    if (node.empty()) return fallback;
    const cv::FileNode n = node[key];
    if (n.empty()) return fallback;
    if (n.isString() && (n.string() == "true" || n.string() == "1")) return true;
    if (n.isString() && (n.string() == "false" || n.string() == "0")) return false;
    if ((n.isReal() || n.isInt()) && (n.real() == 0.0 || n.real() == 1.0)) return n.real() == 1.0;
    throw std::invalid_argument(std::string(key) + " 必须是布尔值");
}

std::string readString(const cv::FileNode& node, const char* key, const std::string& fallback) {
    if (node.empty()) return fallback;
    const cv::FileNode n = node[key];
    if (n.empty()) return fallback;
    if (!n.isString()) throw std::invalid_argument(std::string(key) + " 必须是字符串");
    return n.string();
}

// 扁平数组先统一检查元素类型；各业务分组再检查长度和含义，例如 BGR 必须三个元素。
std::vector<double> readDoubleArray(const cv::FileNode& node, const char* key) {
    std::vector<double> out;
    if (node.empty()) return out;
    const cv::FileNode n = node[key];
    if (n.empty()) return out;
    if (!n.isSeq()) throw std::invalid_argument(std::string(key) + " 必须是数组");
    for (const auto& v : n) {
        // JSON 里 0 / 1 这类整数会解析成 INT 而不是 REAL，两者都要收
        if (!(v.isReal() || v.isInt()) || !std::isfinite(v.real()))
            throw std::invalid_argument(std::string(key) + " 数组元素必须是有限数值");
        out.push_back(v.real());
    }
    return out;
}

std::vector<int> readIntArray(const cv::FileNode& node, const char* key) {
    std::vector<int> out;
    for (double v : readDoubleArray(node, key)) {
        if (v < std::numeric_limits<int>::min() || v > std::numeric_limits<int>::max() ||
            std::trunc(v) != v) throw std::invalid_argument(std::string(key) + " 必须为整数数组");
        out.push_back(static_cast<int>(v));
    }
    return out;
}

}  // namespace

// 针孔近似：fx=(width/2)/tan(HFOV/2)，假定方形像素 fy=fx、主点位于图像中心。
// 这些假设不能代替相机标定；返回内参的畸变默认全零。
CameraIntrinsics estimateIntrinsics(int width, int height, double hfovDeg) {
    CameraIntrinsics intr;
    if (width <= 0 || height <= 0 || !(hfovDeg > 0.0 && hfovDeg < 179.0))
        throw std::invalid_argument("估算相机内参需要正分辨率及 (0,179) 内的 hfovDeg");
    const double hfov = deg2rad(hfovDeg);
    intr.fx = (width * 0.5) / std::tan(hfov * 0.5);
    intr.fy = intr.fx;
    intr.cx = width * 0.5;
    intr.cy = height * 0.5;
    return intr;
}

// 结构体默认成员之外的派生默认值集中在这里，避免分辨率变了但内参仍是旧常量。
// 红色色相跨 HSV 首尾，所以默认配置使用两个色相区间。
VisionConfig defaultVisionConfig() {
    VisionConfig cfg;
    cfg.camera.intrinsics = estimateIntrinsics(cfg.camera.width, cfg.camera.height,
                                               cfg.camera.hfovDeg);
    cfg.detector.hsv = {0, 20, 90, 60, 160, 180, 90, 60};
    return cfg;
}

// 本函数负责文件读取和字段类型，不代替完整语义校验；调用方覆盖命令行后还要 validate。
// 空路径明确使用默认值；非空路径打不开则报错，避免误用默认值启动。
VisionConfig loadVisionConfig(const std::string& path, std::string& warning) {
    VisionConfig cfg = defaultVisionConfig();
    warning.clear();
    if (path.empty()) {
        warning = "未指定配置文件，使用内置默认值";
        return cfg;
    }

    cv::FileStorage fs;
    try {
        fs.open(path, cv::FileStorage::READ);
    } catch (const cv::Exception& e) {
        throw std::invalid_argument("配置文件解析失败: " + std::string(e.what()));
    }
    if (!fs.isOpened()) {
        throw std::invalid_argument("配置文件打不开: " + path);
    }

    // camera：先读取分辨率/HFOV，再推导内参，最后用完整的实测标定值覆盖估算值。
    const cv::FileNode cam = fs["camera"];
    cfg.camera.index = readInt(cam, "index", cfg.camera.index);
    cfg.camera.width = readInt(cam, "width", cfg.camera.width);
    cfg.camera.height = readInt(cam, "height", cfg.camera.height);
    cfg.camera.fps = readInt(cam, "fps", cfg.camera.fps);
    cfg.camera.hfovDeg = readDouble(cam, "hfovDeg", cfg.camera.hfovDeg);
    cfg.camera.useFile = readBool(cam, "useFile", cfg.camera.useFile);
    cfg.camera.file = readString(cam, "file", cfg.camera.file);

    cfg.camera.intrinsics = estimateIntrinsics(cfg.camera.width, cfg.camera.height,
                                               cfg.camera.hfovDeg);
    const bool hasAnyIntrinsics = !cam.empty() &&
        (!cam["fx"].empty() || !cam["fy"].empty() || !cam["cx"].empty() || !cam["cy"].empty());
    if (!hasAnyIntrinsics) {
        warning += "未提供相机内参，已按 HFOV=" + std::to_string(cfg.camera.hfovDeg) +
                   "° 估算；正式使用必须标定。";
    } else {
        if (cam["fx"].empty() || cam["fy"].empty() || cam["cx"].empty() || cam["cy"].empty())
            throw std::invalid_argument("标定内参 fx/fy/cx/cy 必须完整提供");
        cfg.camera.intrinsics.fx = readDouble(cam, "fx", cfg.camera.intrinsics.fx);
        cfg.camera.intrinsics.fy = readDouble(cam, "fy", cfg.camera.intrinsics.fy);
        cfg.camera.intrinsics.cx = readDouble(cam, "cx", cfg.camera.intrinsics.cx);
        cfg.camera.intrinsics.cy = readDouble(cam, "cy", cfg.camera.intrinsics.cy);
        // dist 仅在显式内参分支中读取，顺序为 k1,k2,p1,p2,k3；缺省保留零畸变。
        const auto dist = readDoubleArray(cam, "dist");
        if (!dist.empty() && dist.size() != 5)
            throw std::invalid_argument("camera.dist 当前仅支持 5 个畸变系数");
        for (size_t i = 0; i < dist.size() && i < 5; ++i) {
            cfg.camera.intrinsics.dist[static_cast<int>(i)] = dist[i];
        }
    }

    // localizer：地图提供已知位置参照，场地尺寸提供尺度；其余参数控制匹配过滤和恢复时机。
    // L 只是 cfg.localizer 的引用，下面赋值会直接写入最终配置。
    const cv::FileNode loc = fs["localizer"];
    auto& L = cfg.localizer;
    L.backend = readString(loc, "backend", L.backend);
    L.mapImage = readString(loc, "mapImage", L.mapImage);
    L.fieldWidthM = readDouble(loc, "fieldWidthM", L.fieldWidthM);
    L.fieldHeightM = readDouble(loc, "fieldHeightM", L.fieldHeightM);
    L.cameraHeightM = readDouble(loc, "cameraHeightM", L.cameraHeightM);
    L.heightToleranceM = readDouble(loc, "heightToleranceM", L.heightToleranceM);
    L.searchRadiusM = readDouble(loc, "searchRadiusM", L.searchRadiusM);
    L.siftFeatures = readInt(loc, "siftFeatures", L.siftFeatures);
    L.queryScale = readDouble(loc, "queryScale", L.queryScale);
    L.siftContrastThreshold = readDouble(loc, "siftContrastThreshold", L.siftContrastThreshold);
    L.mapGridSize = readInt(loc, "mapGridSize", L.mapGridSize);
    L.mapFeatureScale = readDouble(loc, "mapFeatureScale", L.mapFeatureScale);
    L.ratio = readDouble(loc, "ratio", L.ratio);
    L.ransacPx = readDouble(loc, "ransacPx", L.ransacPx);
    L.minInliers = readInt(loc, "minInliers", L.minInliers);
    L.maxHypotheses = readInt(loc, "maxHypotheses", L.maxHypotheses);
    L.tracking = readBool(loc, "tracking", L.tracking);
    L.minTrackPoints = readInt(loc, "minTrackPoints", L.minTrackPoints);
    L.reseedPoints = readInt(loc, "reseedPoints", L.reseedPoints);
    L.periodMs = readInt(loc, "periodMs", L.periodMs);
    L.maxTrackAgeMs = readInt(loc, "maxTrackAgeMs", L.maxTrackAgeMs);

    // aruco：布局每四个数表示 id、x 米、y 米、yaw 度；标签尺寸是实际边长。
    const cv::FileNode ar = fs["aruco"];
    cfg.aruco.dictionary = readString(ar, "dictionary", cfg.aruco.dictionary);
    cfg.aruco.tagSizeM = readDouble(ar, "tagSizeM", cfg.aruco.tagSizeM);
    cfg.aruco.layout = readDoubleArray(ar, "layout");

    // detector：颜色和模板共用面积范围/标签，hsv 非空时才覆盖默认红色门限。
    const cv::FileNode det = fs["detector"];
    auto& D = cfg.detector;
    D.backend = readString(det, "backend", D.backend);
    D.periodMs = readInt(det, "periodMs", D.periodMs);
    D.label = readString(det, "label", D.label);
    D.minAreaPx = readDouble(det, "minAreaPx", D.minAreaPx);
    D.maxAreaPx = readDouble(det, "maxAreaPx", D.maxAreaPx);
    D.templateImage = readString(det, "templateImage", D.templateImage);
    D.templateMinInliers = readDouble(det, "templateMinInliers", D.templateMinInliers);
    D.model = readString(det, "model", D.model);
    D.classesFile = readString(det, "classesFile", D.classesFile);
    D.inputSize = readInt(det, "inputSize", D.inputSize);
    D.confidenceThreshold = readDouble(det, "confidenceThreshold", D.confidenceThreshold);
    D.nmsThreshold = readDouble(det, "nmsThreshold", D.nmsThreshold);
    const auto hsv = readIntArray(det, "hsv");
    if (!hsv.empty()) D.hsv = hsv;

    // ledger：把重复观测聚合成场地对象；targetHeightM 是反投影平面，不是相机高度。
    const cv::FileNode led = fs["ledger"];
    auto& G = cfg.ledger;
    G.enabled = readBool(led, "enabled", G.enabled);
    G.mergeRadiusM = readDouble(led, "mergeRadiusM", G.mergeRadiusM);
    G.minVotes = readInt(led, "minVotes", G.minVotes);
    G.targetHeightM = readDouble(led, "targetHeightM", G.targetHeightM);
    G.maxMissFrames = readInt(led, "maxMissFrames", G.maxMissFrames);

    // publisher：stdout/file/UDP 可同时启用，udpPort=0 不创建 UDP 输出端。
    const cv::FileNode pub = fs["publisher"];
    auto& P = cfg.publisher;
    P.toStdout = readBool(pub, "stdout", P.toStdout);
    P.file = readString(pub, "file", P.file);
    P.udpHost = readString(pub, "udpHost", P.udpHost);
    P.udpPort = readInt(pub, "udpPort", P.udpPort);

    // runtime：调度和调试输出开关；maxFrames=0 无限运行，dumpEveryN 是帧间隔。
    const cv::FileNode rt = fs["runtime"];
    cfg.runtime.maxFrames = readInt(rt, "maxFrames", cfg.runtime.maxFrames);
    cfg.runtime.verbose = readInt(rt, "verbose", cfg.runtime.verbose);
    cfg.runtime.dumpDir = readString(rt, "dumpDir", cfg.runtime.dumpDir);
    cfg.runtime.source = readString(rt, "source", cfg.runtime.source);
    cfg.runtime.dumpEveryN = readInt(rt, "dumpEveryN", cfg.runtime.dumpEveryN);

    // synthetic：修改这些值只影响合成源；地图物理尺寸仍统一读取 localizer，避免两套尺度。
    const cv::FileNode sim = fs["synthetic"];
    auto& S = cfg.synthetic;
    S.seed = readInt(sim, "seed", S.seed);
    S.mapWidthPx = readInt(sim, "mapWidthPx", S.mapWidthPx);
    S.occluders = readInt(sim, "occluders", S.occluders);
    S.blurSigma = readDouble(sim, "blurSigma", S.blurSigma);
    S.noiseSigma = readDouble(sim, "noiseSigma", S.noiseSigma);
    S.lightGradient = readDouble(sim, "lightGradient", S.lightGradient);
    S.pitchDeg = readDouble(sim, "pitchDeg", S.pitchDeg);
    S.speedMps = readDouble(sim, "speedMps", S.speedMps);
    S.routeMarginM = readDouble(sim, "routeMarginM", S.routeMarginM);
    S.targetEnabled = readBool(sim, "targetEnabled", S.targetEnabled);
    S.targetGround.x = readDouble(sim, "targetX", S.targetGround.x);
    S.targetGround.y = readDouble(sim, "targetY", S.targetGround.y);
    S.targetRadiusM = readDouble(sim, "targetRadiusM", S.targetRadiusM);
    S.targetCenterHeightM = readDouble(sim, "targetCenterHeightM", S.targetCenterHeightM);
    const auto color = readDoubleArray(sim, "targetBgr");
    if (!color.empty()) {
        if (color.size() != 3) throw std::invalid_argument("synthetic.targetBgr 必须有 3 个元素");
        S.targetBgr = {color[0], color[1], color[2]};
    }

    // Gazebo 图像输入不读取场地真值；超时按真实时间计算，不受仿真暂停影响。
    const auto gz = fs["gazebo"];
    cfg.gazebo.topic = readString(gz, "topic", cfg.gazebo.topic);
    cfg.gazebo.waitTimeoutMs = readInt(gz, "waitTimeoutMs", cfg.gazebo.waitTimeoutMs);

    VLOG_INFO(kTag, "loaded %s (backend=%s/%s)", path.c_str(),
              cfg.localizer.backend.c_str(), cfg.detector.backend.c_str());
    return cfg;
}

// 启动前语义检查：返回第一个问题，由上层打印并终止初始化；不会修改传入配置。
// 地图是否存在、HSV 分组、模板纹理等资源/后端检查还会在各模块 configure 中执行。
bool validateVisionConfig(const VisionConfig& cfg, std::string& err) {
    err.clear();
    const auto fail = [&](const char* message) { err = message; return false; };
    const auto positive = [](double value) { return std::isfinite(value) && value > 0.0; };
    const auto nonnegative = [](double value) { return std::isfinite(value) && value >= 0.0; };
    const auto& C = cfg.camera;
    if (!positive(cfg.localizer.mapFeatureScale) || cfg.localizer.mapFeatureScale < 1.0 ||
        cfg.localizer.mapFeatureScale > 3.0)
        return fail("mapFeatureScale必须在[1,3]内");
    if (!positive(cfg.localizer.queryScale) || cfg.localizer.queryScale > 1.0)
        return fail("localizer.queryScale 必须在 (0,1] 内");
    if (!positive(cfg.localizer.siftContrastThreshold) || cfg.localizer.siftContrastThreshold > 1.0 ||
        cfg.localizer.mapGridSize < 0 || cfg.localizer.mapGridSize > 32)
        return fail("siftContrastThreshold须在(0,1]，mapGridSize须在[0,32]");
    if (cfg.gazebo.topic.size() < 2 || cfg.gazebo.topic.front() != '/' || cfg.gazebo.waitTimeoutMs < 0)
        return fail("gazebo.topic 须为绝对话题，waitTimeoutMs 须非负（0 无限等待）");
    if (C.width <= 0 || C.height <= 0 || C.fps <= 0 || !positive(C.hfovDeg) || C.hfovDeg >= 179.0)
        return fail("camera 分辨率/帧率必须为正，hfovDeg 必须在 (0,179) 内");
    if (!positive(C.intrinsics.fx) || !positive(C.intrinsics.fy) ||
        !std::isfinite(C.intrinsics.cx) || !std::isfinite(C.intrinsics.cy))
        return fail("camera 内参必须有限，fx/fy 必须为正");
    for (double d : C.intrinsics.dist.val)
        if (!std::isfinite(d)) return fail("camera.dist 必须为有限数");
    const auto& D = cfg.detector;
    if (D.backend == "yolo" && (D.model.empty() || D.classesFile.empty() ||
        D.inputSize < 32 || D.inputSize > 2048 || D.inputSize % 32 != 0 ||
        !(D.confidenceThreshold > 0 && D.confidenceThreshold < 1) ||
        !(D.nmsThreshold > 0 && D.nmsThreshold < 1)))
        return fail("YOLO须配置model/classesFile，inputSize为32倍数，confidenceThreshold/nmsThreshold在(0,1)");
    const auto& L = cfg.localizer;
    if (L.backend != "floor_pattern" && L.backend != "aruco" && L.backend != "none")
        return fail("未知 localizer.backend");
    if (cfg.detector.backend != "color" && cfg.detector.backend != "template" &&
        cfg.detector.backend != "yolo" && cfg.detector.backend != "none") return fail("未知 detector.backend");
    if (!positive(L.fieldWidthM) || !positive(L.fieldHeightM) || !positive(L.cameraHeightM) ||
        !positive(L.heightToleranceM) || !std::isfinite(L.searchRadiusM))
        return fail("localizer 场地尺寸、相机高度和高度容差必须为正且有限");
    if (L.siftFeatures < 4 || !(L.ratio > 0.0 && L.ratio < 1.0) || !positive(L.ransacPx) ||
        L.minInliers < 4 || L.minTrackPoints < 4 || L.reseedPoints < L.minTrackPoints ||
        L.maxHypotheses < 1 || L.periodMs < 0 || L.maxTrackAgeMs <= 0)
        return fail("localizer 匹配/跟踪参数不合法：检查点数、ratio、周期和最大跟踪时长");
    if (cfg.detector.periodMs < 0 || !positive(cfg.detector.minAreaPx) ||
        cfg.detector.maxAreaPx < cfg.detector.minAreaPx)
        return fail("detector 周期或面积范围不合法");
    if (!positive(cfg.ledger.mergeRadiusM) || cfg.ledger.minVotes < 1 ||
        cfg.ledger.maxMissFrames < 0 || !std::isfinite(cfg.ledger.targetHeightM))
        return fail("ledger 合并半径、票数或高度不合法");
    if (cfg.publisher.udpPort < 0 || cfg.publisher.udpPort > 65535 ||
        cfg.runtime.dumpEveryN <= 0 || cfg.runtime.maxFrames < 0)
        return fail("publisher.udpPort 或 runtime 帧数/保存间隔不合法");
    const auto& S = cfg.synthetic;
    if (S.mapWidthPx < 64 || S.mapWidthPx > 8192 || S.occluders < 0 || S.occluders > 1000 ||
        !nonnegative(S.blurSigma) || S.blurSigma > 20.0 || !nonnegative(S.noiseSigma) ||
        S.noiseSigma > 255.0 || !(S.lightGradient >= 0.0 && S.lightGradient <= 1.0) ||
        !(S.pitchDeg > 0.0 && S.pitchDeg < 90.0) || !nonnegative(S.speedMps) ||
        !positive(S.routeMarginM) || !positive(S.targetRadiusM))
        return fail("synthetic 地图/干扰/路线参数不合法");
    if (2.0 * S.routeMarginM >= std::min(L.fieldWidthM, L.fieldHeightM))
        return fail("synthetic.routeMarginM 过大，场内无法生成路线");
    // 地图只配置像素宽度，高度按物理宽高比推导；两边都受限以避免异常内存分配。
    const double mapHeight = S.mapWidthPx * L.fieldHeightM / L.fieldWidthM;
    if (!(mapHeight >= 64.0 && mapHeight <= 8192.0))
        return fail("synthetic 地图高度必须在 64～8192 像素内");
    if (S.targetEnabled && (!(S.targetGround.x >= 0.0 && S.targetGround.x <= L.fieldWidthM) ||
        !(S.targetGround.y >= 0.0 && S.targetGround.y <= L.fieldHeightM) ||
        !nonnegative(S.targetCenterHeightM) || S.targetCenterHeightM >= L.cameraHeightM))
        return fail("synthetic 目标必须在场内且低于相机");
    for (int i = 0; i < 3; ++i)
        if (!(S.targetBgr[i] >= 0.0 && S.targetBgr[i] <= 255.0))
            return fail("synthetic.targetBgr 各通道必须在 0～255 内");
    return true;
}

}  // namespace vision
