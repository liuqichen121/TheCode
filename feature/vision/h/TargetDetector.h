/**
 * 目标检测统一接口与二维检测结果声明。
 * 【职责与使用流程】
 *   1. configure 接收 detector 配置；detect 接收 BGR 图像，输出框、中心、标签和质量分。
 *   2. 颜色后端基于 HSV 分割与轮廓筛选；模板后端缓存 SIFT 并以单应定位单个模板实例。
 *   3. NullDetector 为空实现，便于关闭识别；makeDetector 按 backend 创建实例。
 *   4. 检测周期由 Pipeline 控制；true+空列表是正常未检出，不表示发现目标。
 *   5. 像素坐标属于传入图像，反投影和多帧融合由 Pipeline/ObjectLedger 完成。
 * 【接口与实现】
 *   本文件声明共享类型和接口；具体算法见同名 cpp（Log 为头文件内实现）。
 */

#pragma once

#include <opencv2/core.hpp>
#include <opencv2/features2d.hpp>
#include <opencv2/dnn.hpp>

#include <memory>
#include <string>
#include <vector>

#include "VisionConfig.h"

namespace vision {

struct TargetDetection {
    cv::Rect2f box;             ///< 输入图像上的轴对齐矩形（像素）
    cv::Point2f center;         ///< 矩形中心，用于后续固定高度平面反投影
    float confidence = 0.0f;    ///< color/template为启发式质量分；YOLO为网络类别分数，均非定位概率
    std::string label;          ///< color/template为统一标签；YOLO来自类别文件
    int inliers = 0;            ///< 模板后端的几何一致点数；颜色后端不填
};

/// 目标识别模块接口。
class ITargetDetector {
public:
    virtual ~ITargetDetector() = default;
    virtual bool configure(const VisionConfig& cfg, std::string& err) = 0;
    /// 每次清空 out；true 表示调用完成，可以没有目标；返回坐标对应传入图像。
    virtual bool detect(const cv::Mat& bgr, std::vector<TargetDetection>& out) = 0;
    virtual std::string name() const = 0;
};

/// 颜色块检测：地图/玩偶样式未定时可先跑通链路。
class ColorTargetDetector final : public ITargetDetector {
public:
    bool configure(const VisionConfig& cfg, std::string& err) override;
    bool detect(const cv::Mat& bgr, std::vector<TargetDetection>& out) override;
    std::string name() const override { return "color"; }

private:
    DetectorConfig cfg_;
    std::vector<HsvRange> ranges_;
    cv::Mat kernel_;
};

/// 模板匹配检测：给定玩偶模板图，SIFT + 比率测试 + 单应性定位。
class TemplateTargetDetector final : public ITargetDetector {
public:
    bool configure(const VisionConfig& cfg, std::string& err) override;
    bool detect(const cv::Mat& bgr, std::vector<TargetDetection>& out) override;
    std::string name() const override { return "template"; }

private:
    DetectorConfig cfg_;
    cv::Mat templateBgr_;
    cv::Mat templateGray_;
    std::vector<cv::KeyPoint> templateKp_;
    cv::Mat templateDesc_;
    cv::Ptr<cv::SIFT> sift_;
    cv::Ptr<cv::FlannBasedMatcher> matcher_;
};

/// YOLO ONNX 检测：一次加载网络，每车独立实例，CPU 推理；坐标还原到原图。
class YoloTargetDetector final : public ITargetDetector {
public:
    bool configure(const VisionConfig& cfg, std::string& err) override;
    bool detect(const cv::Mat& bgr, std::vector<TargetDetection>& out) override;
    std::string name() const override { return "yolo"; }
    // 独立后处理入口便于验证张量布局、letterbox还原和按类别NMS。
    static std::vector<TargetDetection> decode(const cv::Mat& output,
        const std::vector<std::string>& classes, const DetectorConfig& cfg,
        cv::Size original, cv::Size resized, cv::Point padding);
private:
    DetectorConfig cfg_;
    cv::dnn::Net net_;
    std::vector<std::string> classes_;
};

/// 空检测器：目标样式完全未定时占位，保证链路可运行。
class NullDetector final : public ITargetDetector {
public:
    bool configure(const VisionConfig&, std::string&) override { return true; }
    bool detect(const cv::Mat&, std::vector<TargetDetection>& out) override {
        out.clear();
        return true;
    }
    std::string name() const override { return "none"; }
};

std::unique_ptr<ITargetDetector> makeDetector(const std::string& backend);

}  // namespace vision
