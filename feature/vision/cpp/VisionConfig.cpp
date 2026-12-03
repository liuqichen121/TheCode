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

double readDouble(const cv::FileNode& node, const char* key, double fallback) {
    if (node.empty()) return fallback;
    const cv::FileNode n = node[key];
    if (n.empty()) return fallback;
    if (!(n.isReal() || n.isInt()) || !std::isfinite(n.real()))
        throw std::invalid_argument(std::string(key) + " 必须是有限数值");
    return n.real();
}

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

VisionConfig defaultVisionConfig() {
    VisionConfig cfg;
    cfg.camera.intrinsics = estimateIntrinsics(cfg.camera.width, cfg.camera.height,
                                               cfg.camera.hfovDeg);
    cfg.detector.hsv = {0, 20, 90, 60, 160, 180, 90, 60};
    return cfg;
}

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
        const auto dist = readDoubleArray(cam, "dist");
        if (!dist.empty() && dist.size() != 5)
            throw std::invalid_argument("camera.dist 当前仅支持 5 个畸变系数");
        for (size_t i = 0; i < dist.size() && i < 5; ++i) {
            cfg.camera.intrinsics.dist[static_cast<int>(i)] = dist[i];
        }
    }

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
    L.ratio = readDouble(loc, "ratio", L.ratio);
    L.ransacPx = readDouble(loc, "ransacPx", L.ransacPx);
    L.minInliers = readInt(loc, "minInliers", L.minInliers);
    L.maxHypotheses = readInt(loc, "maxHypotheses", L.maxHypotheses);
    L.tracking = readBool(loc, "tracking", L.tracking);
    L.minTrackPoints = readInt(loc, "minTrackPoints", L.minTrackPoints);
    L.reseedPoints = readInt(loc, "reseedPoints", L.reseedPoints);
    L.periodMs = readInt(loc, "periodMs", L.periodMs);
    L.maxTrackAgeMs = readInt(loc, "maxTrackAgeMs", L.maxTrackAgeMs);

    const cv::FileNode ar = fs["aruco"];
    cfg.aruco.dictionary = readString(ar, "dictionary", cfg.aruco.dictionary);
    cfg.aruco.tagSizeM = readDouble(ar, "tagSizeM", cfg.aruco.tagSizeM);
    cfg.aruco.layout = readDoubleArray(ar, "layout");

    const cv::FileNode det = fs["detector"];
    auto& D = cfg.detector;
    D.backend = readString(det, "backend", D.backend);
    D.periodMs = readInt(det, "periodMs", D.periodMs);
    D.label = readString(det, "label", D.label);
    D.minAreaPx = readDouble(det, "minAreaPx", D.minAreaPx);
    D.maxAreaPx = readDouble(det, "maxAreaPx", D.maxAreaPx);
    D.templateImage = readString(det, "templateImage", D.templateImage);
    D.templateMinInliers = readDouble(det, "templateMinInliers", D.templateMinInliers);
    const auto hsv = readIntArray(det, "hsv");
    if (!hsv.empty()) D.hsv = hsv;

    const cv::FileNode led = fs["ledger"];
    auto& G = cfg.ledger;
    G.enabled = readBool(led, "enabled", G.enabled);
    G.mergeRadiusM = readDouble(led, "mergeRadiusM", G.mergeRadiusM);
    G.minVotes = readInt(led, "minVotes", G.minVotes);
    G.targetHeightM = readDouble(led, "targetHeightM", G.targetHeightM);
    G.maxMissFrames = readInt(led, "maxMissFrames", G.maxMissFrames);

    const cv::FileNode pub = fs["publisher"];
    auto& P = cfg.publisher;
    P.toStdout = readBool(pub, "stdout", P.toStdout);
    P.file = readString(pub, "file", P.file);
    P.udpHost = readString(pub, "udpHost", P.udpHost);
    P.udpPort = readInt(pub, "udpPort", P.udpPort);

    const cv::FileNode rt = fs["runtime"];
    cfg.runtime.maxFrames = readInt(rt, "maxFrames", cfg.runtime.maxFrames);
    cfg.runtime.verbose = readInt(rt, "verbose", cfg.runtime.verbose);
    cfg.runtime.dumpDir = readString(rt, "dumpDir", cfg.runtime.dumpDir);
    cfg.runtime.source = readString(rt, "source", cfg.runtime.source);
    cfg.runtime.dumpEveryN = readInt(rt, "dumpEveryN", cfg.runtime.dumpEveryN);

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

    VLOG_INFO(kTag, "loaded %s (backend=%s/%s)", path.c_str(),
              cfg.localizer.backend.c_str(), cfg.detector.backend.c_str());
    return cfg;
}

bool validateVisionConfig(const VisionConfig& cfg, std::string& err) {
    err.clear();
    const auto fail = [&](const char* message) { err = message; return false; };
    const auto positive = [](double value) { return std::isfinite(value) && value > 0.0; };
    const auto nonnegative = [](double value) { return std::isfinite(value) && value >= 0.0; };
    const auto& C = cfg.camera;
    if (C.width <= 0 || C.height <= 0 || C.fps <= 0 || !positive(C.hfovDeg) || C.hfovDeg >= 179.0)
        return fail("camera 分辨率/帧率必须为正，hfovDeg 必须在 (0,179) 内");
    if (!positive(C.intrinsics.fx) || !positive(C.intrinsics.fy) ||
        !std::isfinite(C.intrinsics.cx) || !std::isfinite(C.intrinsics.cy))
        return fail("camera 内参必须有限，fx/fy 必须为正");
    for (double d : C.intrinsics.dist.val)
        if (!std::isfinite(d)) return fail("camera.dist 必须为有限数");
    const auto& L = cfg.localizer;
    if (L.backend != "floor_pattern" && L.backend != "aruco" && L.backend != "none")
        return fail("未知 localizer.backend");
    if (cfg.detector.backend != "color" && cfg.detector.backend != "template" &&
        cfg.detector.backend != "none") return fail("未知 detector.backend");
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
