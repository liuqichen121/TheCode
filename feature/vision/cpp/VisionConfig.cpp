#include "VisionConfig.h"

#include <opencv2/core.hpp>

#include <algorithm>
#include <cmath>

#include "Log.h"

namespace vision {
namespace {

constexpr const char* kTag = "config";

double readDouble(const cv::FileNode& node, const char* key, double fallback) {
    if (node.empty()) return fallback;
    const cv::FileNode n = node[key];
    if (n.empty() || !(n.isReal() || n.isInt())) return fallback;
    return n.real();
}

int readInt(const cv::FileNode& node, const char* key, int fallback) {
    if (node.empty()) return fallback;
    const cv::FileNode n = node[key];
    if (n.empty() || !(n.isReal() || n.isInt())) return fallback;
    return static_cast<int>(std::lround(n.real()));
}

bool readBool(const cv::FileNode& node, const char* key, bool fallback) {
    if (node.empty()) return fallback;
    const cv::FileNode n = node[key];
    if (n.empty()) return fallback;
    if (n.isString()) return n.string() == "true" || n.string() == "1";
    if (n.isReal() || n.isInt()) return n.real() != 0.0;
    return fallback;
}

std::string readString(const cv::FileNode& node, const char* key, const std::string& fallback) {
    if (node.empty()) return fallback;
    const cv::FileNode n = node[key];
    if (n.empty() || !n.isString()) return fallback;
    return n.string();
}

std::vector<double> readDoubleArray(const cv::FileNode& node, const char* key) {
    std::vector<double> out;
    if (node.empty()) return out;
    const cv::FileNode n = node[key];
    if (n.empty() || !n.isSeq()) return out;
    for (const auto& v : n) {
        // JSON 里 0 / 1 这类整数会解析成 INT 而不是 REAL，两者都要收
        if (v.isReal() || v.isInt()) out.push_back(v.real());
    }
    return out;
}

std::vector<int> readIntArray(const cv::FileNode& node, const char* key) {
    std::vector<int> out;
    for (double v : readDoubleArray(node, key)) out.push_back(static_cast<int>(std::lround(v)));
    return out;
}

}  // namespace

CameraIntrinsics estimateIntrinsics(int width, int height, double hfovDeg) {
    CameraIntrinsics intr;
    if (width <= 0 || height <= 0) return intr;
    const double hfov = deg2rad(hfovDeg > 1.0 ? hfovDeg : 100.0);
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
        warning = "配置文件解析失败: " + std::string(e.what());
        return cfg;
    }
    if (!fs.isOpened()) {
        warning = "配置文件打不开: " + path;
        return cfg;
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
    if (cam.empty() || cam["fx"].empty()) {
        warning += "未提供相机内参，已按 HFOV=" + std::to_string(cfg.camera.hfovDeg) +
                   "° 估算；正式使用必须标定。";
    } else {
        cfg.camera.intrinsics.fx = readDouble(cam, "fx", cfg.camera.intrinsics.fx);
        cfg.camera.intrinsics.fy = readDouble(cam, "fy", cfg.camera.intrinsics.fy);
        cfg.camera.intrinsics.cx = readDouble(cam, "cx", cfg.camera.intrinsics.cx);
        cfg.camera.intrinsics.cy = readDouble(cam, "cy", cfg.camera.intrinsics.cy);
        const auto dist = readDoubleArray(cam, "dist");
        for (size_t i = 0; i < dist.size() && i < 5; ++i) {
            cfg.camera.intrinsics.dist[i] = dist[i];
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

    VLOG_INFO(kTag, "loaded %s (backend=%s/%s)", path.c_str(),
              cfg.localizer.backend.c_str(), cfg.detector.backend.c_str());
    return cfg;
}

}  // namespace vision
