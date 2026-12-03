/**
 * 对正在运行且暂停的 vision_arena 进行集成检查，无需人工按键或打开 GUI。
 * 输入：地图 PNG 路径、相机截图保存路径；GZ_PARTITION 必须与被测世界相同。
 * 步骤：订阅 RGB/里程计 → 服务单步推进 → 截图并验证地图匹配 → 发布各按键编码 →
 *       检查前后平移、左右旋转及 S 停车。按键经过世界中的 TriggeredPublisher 映射。
 * 结果：输出位移/转角和 PASS；失败抛异常并返回 1，保留诊断截图。
 * 运行会移动小车，只应连接独立测试场景；验证结束保持暂停并发送停车键。
 * 此工具不是视觉实时输入源，不会将 Gazebo 真值传给定位算法。
 */
#include "Localizer.h"
#include "TargetDetector.h"
#include "VisionConfig.h"

#include <gz/msgs/boolean.pb.h>
#include <gz/msgs/image.pb.h>
#include <gz/msgs/int32.pb.h>
#include <gz/msgs/odometry.pb.h>
#include <gz/msgs/pose_v.pb.h>
#include <gz/msgs/world_control.pb.h>
#include <gz/transport/Node.hh>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <chrono>
#include <cmath>
#include <condition_variable>
#include <functional>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace {
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
struct Observation {
    double x = 0, y = 0, yaw = 0, speed = 0, turn = 0;
    double worldX = 0, worldY = 0, worldYaw = 0;
    bool hasWorldPose = false;
    int64_t stamp = -1;
};
}

int main(int argc, char** argv) {
    try {
        require(argc == 3, "用法: vision_gazebo_check 地图.png 截图.png（场景需暂停）");
        std::mutex mutex;
        std::condition_variable changed;
        cv::Mat latestImage;
        Observation latest;
        gz::transport::Node node;
        std::function<void(const gz::msgs::Image&)> onImage = [&](const auto& message) {
            if (message.pixel_format_type() != gz::msgs::RGB_INT8 ||
                message.width() != 1280 || message.height() != 720 ||
                message.step() < message.width() * 3 ||
                message.data().size() < static_cast<size_t>(message.step()) * message.height()) return;
            const cv::Mat rgb(message.height(), message.width(), CV_8UC3,
                              const_cast<char*>(message.data().data()), message.step());
            cv::Mat bgr;
            cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
            std::lock_guard<std::mutex> lock(mutex);
            latestImage = bgr;
            changed.notify_all();
        };
        std::function<void(const gz::msgs::Odometry&)> onOdom = [&](const auto& message) {
            std::lock_guard<std::mutex> lock(mutex);
            const auto& q = message.pose().orientation();
            latest.x = message.pose().position().x();
            latest.y = message.pose().position().y();
            latest.yaw = std::atan2(2 * (q.w()*q.z() + q.x()*q.y()),
                                    1 - 2 * (q.y()*q.y() + q.z()*q.z()));
            latest.speed = message.twist().linear().x();
            latest.turn = message.twist().angular().z();
            latest.stamp = message.header().stamp().sec() * 1000000000LL +
                           message.header().stamp().nsec();
            changed.notify_all();
        };
        require(node.Subscribe("/vision_car/camera", onImage), "订阅相机失败");
        require(node.Subscribe("/model/vision_car/odometry", onOdom), "订阅里程计失败");
        // 同时检查物理世界位姿，避免轮子空转但轮式里程计仍报告移动的假通过。
        std::function<void(const gz::msgs::Pose_V&)> onWorld = [&](const auto& message) {
            for (const auto& pose : message.pose()) {
                if (pose.name() != "vision_car") continue;
                std::lock_guard<std::mutex> lock(mutex);
                const auto& q = pose.orientation();
                latest.worldX = pose.position().x();
                latest.worldY = pose.position().y();
                latest.worldYaw = std::atan2(2 * (q.w()*q.z() + q.x()*q.y()),
                                              1 - 2 * (q.y()*q.y() + q.z()*q.z()));
                latest.hasWorldPose = true;
                changed.notify_all();
            }
        };
        require(node.Subscribe("/world/vision_arena/dynamic_pose/info", onWorld), "订阅世界位姿失败");
        auto keyboard = node.Advertise<gz::msgs::Int32>("/keyboard/keypress");
        require(keyboard.Valid(), "创建按键发布端失败");
        // 等待节点发现；各按键发布后也留出到达控制器的时间，再推进物理仿真。
        std::this_thread::sleep_for(std::chrono::seconds(1));
        int64_t targetTime = 0;
        auto step = [&](unsigned count) {
            gz::msgs::WorldControl request;
            request.set_pause(true);
            request.set_multi_step(count);
            gz::msgs::Boolean response;
            bool result = false;
            require(node.Request("/world/vision_arena/control", request, 5000, response, result)
                        && result && response.data(), "推进仿真失败，检查分组和暂停状态");
            targetTime += static_cast<int64_t>(count) * 1000000;
            std::unique_lock<std::mutex> lock(mutex);
            require(changed.wait_for(lock, std::chrono::seconds(30), [&] {
                return latest.stamp >= targetTime - 40000000 && !latestImage.empty() && latest.hasWorldPose;
            }), "等待里程计/相机超时");
            return latest;
        };
        auto key = [&](int code) {
            gz::msgs::Int32 message;
            message.set_data(code);
            require(keyboard.Publish(message), "发送按键失败");
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
        };
        step(500);
        cv::Mat image;
        {
            std::lock_guard<std::mutex> lock(mutex);
            image = latestImage.clone();
        }
        require(cv::imwrite(argv[2], image), "保存相机截图失败");
        auto cfg = vision::defaultVisionConfig();
        cfg.localizer.mapImage = argv[1];
        cfg.localizer.periodMs = 0;
        vision::FloorPatternLocalizer localizer;
        std::string error;
        require(localizer.configure(cfg, cfg.camera.intrinsics, error), error.c_str());
        cv::Mat gray;
        cv::cvtColor(image, gray, cv::COLOR_BGR2GRAY);
        vision::LocalizationResult pose;
        require(localizer.process(gray, nullptr, pose, 0), "真实渲染画面不能匹配地面图，检查纹理 UV/光照");
        std::cout << "camera: " << image.cols << 'x' << image.rows
                  << ", map pose: " << vision::toString(pose.pose) << '\n';
        require(std::hypot(pose.pose.x - 0.4, pose.pose.y - 0.4) < 0.05,
                "地图方向或相机位置不一致，初始位置误差超过 5 cm");
        require(std::abs(vision::wrapPi(pose.pose.yaw - vision::deg2rad(90))) < vision::deg2rad(3),
                "地图或相机航向误差超过 3 度");
        vision::ColorTargetDetector detector;
        require(detector.configure(cfg, error), error.c_str());
        std::vector<vision::TargetDetection> detections;
        require(detector.detect(image, detections) && !detections.empty(), "初始画面未检出目标代理");
        auto before = step(100);
        for (int code : {16777235, 16777237, 16777234, 16777236}) {
            key(code);
            const auto after = step(800);
            const double distance = std::hypot(after.x-before.x, after.y-before.y);
            const double forward = (after.x-before.x)*std::cos(before.yaw) +
                                   (after.y-before.y)*std::sin(before.yaw);
            const double turn = vision::wrapPi(after.yaw-before.yaw);
            const double actualDistance = std::hypot(after.worldX-before.worldX, after.worldY-before.worldY);
            const double actualForward = (after.worldX-before.worldX)*std::cos(before.worldYaw) +
                                         (after.worldY-before.worldY)*std::sin(before.worldYaw);
            const double actualTurn = vision::wrapPi(after.worldYaw-before.worldYaw);
            std::cout << "key " << code << ": distance=" << distance
                      << " m, forward=" << forward << " m, yaw=" << turn
                      << " rad; physical distance=" << actualDistance << " m, yaw=" << actualTurn << " rad\n";
            if (code == 16777235) require(forward > 0.08 && std::abs(turn) < 0.08, "上键未直行前进");
            if (code == 16777237) require(forward < -0.08 && std::abs(turn) < 0.08, "下键未直行后退");
            if (code == 16777234) require(turn > 0.3 && distance < 0.03, "左键未原地左转");
            if (code == 16777236) require(turn < -0.3 && distance < 0.03, "右键未原地右转");
            if (code == 16777235) require(actualForward > 0.08 && std::abs(actualTurn) < 0.08, "物理小车未直行前进");
            if (code == 16777237) require(actualForward < -0.08 && std::abs(actualTurn) < 0.08, "物理小车未直行后退");
            if (code == 16777234) require(actualTurn > 0.3 && actualDistance < 0.03, "物理小车未原地左转");
            if (code == 16777236) require(actualTurn < -0.3 && actualDistance < 0.03, "物理小车未原地右转");
            key(83);
            before = step(200);
            require(std::abs(before.speed) < 0.02 && std::abs(before.turn) < 0.05, "S 未停车");
        }
        std::cout << "GAZEBO SCENE PASS\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "GAZEBO SCENE FAIL: " << error.what() << '\n';
        return 1;
    }
}
