/**
 * 视觉计算预算测量工具：使用当前 FrameSource/Pipeline，记录每个实际处理帧的阶段耗时。
 * 输入：配置路径、测量帧数、CSV 路径；使用配置中的输入源（Gazebo 需可选构建）。
 * 步骤：初始化 → 预热 10 帧 → 连续计时 → 写 CSV → 在样本图上测 SIFT/匹配/几何调用。
 * 输出：初始化、等帧、处理、定位、检测耗时、进程 CPU 时间、特征数、内存和几何微基准。
 * 边界：不保存 PNG，不写业务结果文件；保留 JSON 构造但以计数输出端替代实际 I/O。
 *       不测 Gazebo 渲染开销，不将 CPU 毫秒误称为 FLOPs；微基准在采样完成后单独运行。
 */
#include "FrameSource.h"
#include "Pipeline.h"

#include <opencv2/features2d.hpp>
#include <opencv2/flann.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <sys/resource.h>

namespace {
using Clock = std::chrono::steady_clock;
double ms(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}
struct CounterSink final : vision::IResultSink {
    size_t bytes = 0;
    bool open(std::string&) override { return true; }
    void publish(const std::string& s) override { bytes += s.size(); }
    std::string describe() const override { return "counter"; }
};
template<class F> double micro(int count, F fn) {
    const auto start = Clock::now();
    for (int i = 0; i < count; ++i) fn();
    return ms(start) / count;
}
}

int main(int argc, char** argv) {
    try {
        std::cout << std::unitbuf;
        if (argc != 4) throw std::invalid_argument("用法: vision_profile 配置.json 帧数 输出.csv");
        size_t consumed = 0;
        const int count = std::stoi(argv[2], &consumed);
        if (consumed != std::string(argv[2]).size() || count < 1)
            throw std::invalid_argument("帧数必须为正整数");
        std::string warning, error;
        const auto cfg = vision::loadVisionConfig(argv[1], warning);
        if (!vision::validateVisionConfig(cfg, error)) throw std::runtime_error(error);
        const auto initStart = Clock::now();
        auto source = vision::FrameSource::create(cfg, error);
        if (!source) throw std::runtime_error(error);
        vision::Pipeline pipeline;
        if (!pipeline.init(cfg, error)) throw std::runtime_error(error);
        std::cout << "opencv=" << CV_VERSION << ", threads=" << cv::getNumThreads()
                  << ", init_ms=" << ms(initStart) << '\n';
        CounterSink sink;
        pipeline.setMapSink(&sink);
        const std::filesystem::path path(argv[3]);
        if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path());
        std::ofstream csv(path);
        if (!csv) throw std::runtime_error("无法写 CSV");
        csv << "frame,stamp_ns,read_ms,process_ms,cpu_ms,localize_ms,detect_ms,valid,tracked,inliers,matches,detections\n";
        vision::Frame frame;
        vision::PipelineOutput output;
        for (int i = 0; i < 10; ++i) {
            if (!source->read(frame)) throw std::runtime_error("预热期间输入结束");
            pipeline.processFrame(frame, output);
        }
        cv::Mat sample;
        vision::CameraPose sampleCamera;
        auto wallStart = Clock::now();
        const auto cpuStart = std::clock();
        int64_t firstStamp = -1, lastStamp = -1;
        for (int i = 0; i < count; ++i) {
            auto start = Clock::now();
            if (!source->read(frame)) throw std::runtime_error("测量期间输入结束");
            const double readMs = ms(start);
            start = Clock::now();
            const auto cpu0 = std::clock();
            pipeline.processFrame(frame, output);
            const double processMs = ms(start);
            const double cpuMs = 1000.0 * (std::clock() - cpu0) / CLOCKS_PER_SEC;
            csv << i << ',' << frame.stampNs << ',' << readMs << ',' << processMs << ',' << cpuMs
                << ',' << output.localizeMs << ',' << output.detectMs << ',' << output.hasPose
                << ',' << output.pose.tracked << ',' << output.pose.inliers << ',' << output.pose.goodMatches
                << ',' << output.detections.size() << '\n';
            if (sample.empty() && output.hasPose) {
                sample = frame.bgr.clone();
                sampleCamera = output.pose.camera;
            }
            if (firstStamp < 0) firstStamp = frame.stampNs;
            lastStamp = frame.stampNs;
        }
        std::cout << "frames=" << count << ", wall_ms=" << ms(wallStart)
                  << ", process_cpu_ms=" << 1000.0 * (std::clock()-cpuStart)/CLOCKS_PER_SEC
                  << ", sim_span_s=" << (lastStamp-firstStamp)*1e-9 << ", json_bytes=" << sink.bytes << '\n';
        // 连续采样结束就解除输入订阅，避免图像回调影响随后独立的微基准与资源释放。
        source.reset();
        rusage pipelineUsage{};
        getrusage(RUSAGE_SELF, &pipelineUsage);
        std::cout << "pipeline_peak_rss_kib=" << pipelineUsage.ru_maxrss << '\n';
        // 独立微基准不计入上述连续流水线统计，不对主流程插入额外图像处理。
        if (!sample.empty()) {
            cv::Mat gray, map = cv::imread(cfg.localizer.mapImage, cv::IMREAD_GRAYSCALE);
            cv::cvtColor(sample, gray, cv::COLOR_BGR2GRAY);
            auto sift = cv::SIFT::create(cfg.localizer.siftFeatures);
            std::vector<cv::KeyPoint> kp, mapKp;
            cv::Mat desc, mapDesc;
            sift->detectAndCompute(map, cv::noArray(), mapKp, mapDesc);
            const double siftMs = micro(8, [&] { sift->detectAndCompute(gray, cv::noArray(), kp, desc); });
            auto matcher = cv::makePtr<cv::FlannBasedMatcher>(
                cv::makePtr<cv::flann::KDTreeIndexParams>(5), cv::makePtr<cv::flann::SearchParams>(64));
            std::vector<std::vector<cv::DMatch>> matches;
            const double matchMs = micro(8, [&] { matcher->knnMatch(desc, mapDesc, matches, 2); });
            matcher->add(std::vector<cv::Mat>{mapDesc});
            matcher->train();
            const double cachedMs = micro(8, [&] { matcher->knnMatch(desc, matches, 2); });
            std::cout << "map_features=" << mapKp.size() << ", query_features=" << kp.size()
                      << ", descriptor_dim=" << desc.cols << ", descriptor_bytes=" << desc.elemSize()
                      << ", micro_query_scale=1, sift_ms=" << siftMs << ", flann_with_index_ms=" << matchMs
                      << ", flann_cached_ms=" << cachedMs << '\n';
            const auto& r = sampleCamera.R;
            const auto& t = sampleCamera.t;
            const vision::GroundMapper mapper{cfg.localizer.fieldWidthM / map.cols, cfg.localizer.fieldHeightM};
            const auto H = cfg.camera.intrinsics.K() * cv::Matx33d(r(0,0),r(0,1),t[0],r(1,0),r(1,1),t[1],r(2,0),r(2,1),t[2]) * mapper.planeMatrix();
            vision::CameraPose recovered;
            vision::Pose2D planar;
            cv::Point2d point;
            std::cout << "homography_pose_ms=" << micro(10000, [&] {
                vision::poseFromPlaneHomography(H, cfg.camera.intrinsics, mapper, recovered);
            }) << ", xy_yaw_ms=" << micro(20000, [&] {
                planar = vision::pose2DFromCamera(sampleCamera);
            }) << ", backproject_ms=" << micro(20000, [&] {
                vision::backProjectToPlane({640,500}, sampleCamera, cfg.camera.intrinsics, cfg.ledger.targetHeightM, point);
            }) << ", morphology_kernel_nonzero=" << cv::countNonZero(cv::getStructuringElement(cv::MORPH_ELLIPSE,{5,5})) << '\n';
        }
        rusage usage{};
        getrusage(RUSAGE_SELF, &usage);
        std::cout << "peak_rss_kib=" << usage.ru_maxrss << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
