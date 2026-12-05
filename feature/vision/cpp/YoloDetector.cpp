/**
 * YOLOv8/YOLO11 detect ONNX 的 OpenCV DNN CPU 后端。
 * 输入：detector.model/classesFile/inputSize/confidenceThreshold/nmsThreshold 与原始BGR帧。
 * 步骤：加载一次网络和类别→保持比例缩放并用114补边→RGB归一化→网络前向→
 *       解码 [1,4+C,N] 或 [1,N,4+C]→逐类别NMS→去补边并还原原图框。
 * 输出：原图像素框、框中心、类别与网络分数，复用Pipeline的target/object发布接口。
 * 契约：仅固定batch=1、FP32、无objectness、无内置NMS的detect模型；不猜测其他输出格式。
 * 目标三维坐标仍取决于独立相机定位和ledger高度假设；网络分数不是定位置信度。
 */
#include "TargetDetector.h"
#include "Log.h"
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <stdexcept>

namespace vision {
bool YoloTargetDetector::configure(const VisionConfig& cfg, std::string& err) {
    cfg_ = cfg.detector;
    classes_.clear();
    std::ifstream file(cfg_.classesFile);
    if (!file) { err = "YOLO类别文件无法读取: " + cfg_.classesFile; return false; }
    std::string label;
    while (std::getline(file, label)) {
        if (!label.empty() && label.back() == '\r') label.pop_back();
        if (label.empty()) { err = "YOLO类别文件不能有空行"; return false; }
        classes_.push_back(label);
    }
    if (classes_.empty()) { err = "YOLO类别列表为空"; return false; }
    try {
        net_ = cv::dnn::readNetFromONNX(cfg_.model);
        net_.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
        net_.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
        // 启动时检查模型/类别数/导出尺寸，避免运行后才发现布局不兼容。
        std::vector<TargetDetection> ignored;
        if (!detect(cv::Mat(cfg_.inputSize, cfg_.inputSize, CV_8UC3, cv::Scalar(114,114,114)), ignored)) {
            err = "YOLO模型前向或输出布局检查失败，请检查导出参数与类别数"; return false;
        }
    } catch (const std::exception& e) { err = "YOLO模型加载失败: " + std::string(e.what()); return false; }
    VLOG_INFO("yolo", "ONNX CPU ready: %s, classes=%zu, input=%d", cfg_.model.c_str(), classes_.size(), cfg_.inputSize);
    return true;
}

std::vector<TargetDetection> YoloTargetDetector::decode(const cv::Mat& output,
    const std::vector<std::string>& classes, const DetectorConfig& cfg,
    cv::Size original, cv::Size resized, cv::Point padding) {
    const int channels = 4 + static_cast<int>(classes.size());
    if (classes.empty() || output.type() != CV_32F || output.dims != 3 || output.size[0] != 1 ||
        (output.size[1] != channels && output.size[2] != channels) ||
        original.area() <= 0 || resized.area() <= 0)
        throw std::runtime_error("YOLO输出须为[1,4+类别数,N]或[1,N,4+类别数] FP32；不支持内置NMS/分割/姿态");
    cv::Mat contiguous = output.isContinuous() ? output : output.clone();
    const bool transposed = output.size[1] == channels;
    const int count = transposed ? output.size[2] : output.size[1];
    const float* data = contiguous.ptr<float>();
    const auto value = [&](int n, int c) { return transposed ? data[c * count + n] : data[n * channels + c]; };
    std::vector<cv::Rect2d> boxes;
    std::vector<float> scores;
    std::vector<int> ids;
    const double sx = static_cast<double>(resized.width) / original.width;
    const double sy = static_cast<double>(resized.height) / original.height;
    for (int n = 0; n < count; ++n) {
        int id = -1; float score = static_cast<float>(cfg.confidenceThreshold);
        for (int c = 0; c < static_cast<int>(classes.size()); ++c) {
            float s = value(n, c+4);
            if (std::isfinite(s) && s >= score && s <= 1.f) { id = c; score = s; }
        }
        if (id < 0) continue;
        double x=value(n,0), y=value(n,1), w=value(n,2), h=value(n,3);
        if (!std::isfinite(x+y+w+h) || w<=0 || h<=0) continue;
        // 分别使用实际舍入后的x/y比例，避免letterbox缩放舍入引入系统偏移。
        cv::Rect2d box((x-w/2-padding.x)/sx, (y-h/2-padding.y)/sy, w/sx, h/sy);
        box &= cv::Rect2d(0,0,original.width,original.height);
        if (box.area() <= 0) continue;
        boxes.push_back(box); scores.push_back(score); ids.push_back(id);
    }
    std::map<int,std::vector<int>> groups;
    for (int i=0;i<static_cast<int>(ids.size());++i) groups[ids[i]].push_back(i);
    std::vector<TargetDetection> result;
    for (const auto& group : groups) {
        std::vector<cv::Rect2d> classBoxes; std::vector<float> classScores;
        for (int i : group.second) { classBoxes.push_back(boxes[i]); classScores.push_back(scores[i]); }
        std::vector<int> keep;
        cv::dnn::NMSBoxes(classBoxes,classScores,static_cast<float>(cfg.confidenceThreshold),
                          static_cast<float>(cfg.nmsThreshold),keep);
        for (int k : keep) {
            int i=group.second[k]; TargetDetection d;
            d.box=boxes[i]; d.center={d.box.x+d.box.width/2,d.box.y+d.box.height/2};
            d.label=classes[ids[i]]; d.confidence=scores[i]; result.push_back(d);
        }
    }
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.confidence>b.confidence;});
    return result;
}

bool YoloTargetDetector::detect(const cv::Mat& bgr, std::vector<TargetDetection>& out) {
    out.clear(); if (bgr.empty() || bgr.type()!=CV_8UC3) return false;
    try {
        double scale=std::min(static_cast<double>(cfg_.inputSize)/bgr.cols,
                              static_cast<double>(cfg_.inputSize)/bgr.rows);
        cv::Size size(std::max(1,static_cast<int>(std::round(bgr.cols*scale))),
                      std::max(1,static_cast<int>(std::round(bgr.rows*scale))));
        cv::Point pad((cfg_.inputSize-size.width)/2,(cfg_.inputSize-size.height)/2);
        cv::Mat input(cfg_.inputSize,cfg_.inputSize,CV_8UC3,cv::Scalar(114,114,114)), resized;
        cv::resize(bgr,resized,size); resized.copyTo(input(cv::Rect(pad,size)));
        net_.setInput(cv::dnn::blobFromImage(input,1.0/255.0,{},cv::Scalar(),true,false,CV_32F));
        std::vector<cv::Mat> outputs; net_.forward(outputs,net_.getUnconnectedOutLayersNames());
        if (outputs.size()!=1) throw std::runtime_error("YOLO仅支持单输出detect模型");
        out=decode(outputs.front(),classes_,cfg_,bgr.size(),size,pad);
        return true;
    } catch (const std::exception& e) { VLOG_ERROR("yolo","推理失败: %s",e.what()); return false; }
}
} // namespace vision
