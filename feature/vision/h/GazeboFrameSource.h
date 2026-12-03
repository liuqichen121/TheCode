/**
 * Gazebo 图像输入接口：将 gz.msgs.Image 解码为普通 Frame，供现有 Pipeline 处理。
 * 输入：GazeboConfig 的相机话题/超时，CameraConfig 的预期分辨率，以及消息像素/时间戳。
 * 步骤：验证布局和仿真时间 → 按行跨度转换为独立 BGR 图像 → 最新帧缓存 → 主循环读取。
 * 输出：Frame 中保留纳秒仿真时间；不填 groundTruth，不依赖 ROS，不改变定位算法。
 * decode 是可单独测试的消息边界；工厂创建订阅源，仅在 VISION_WITH_GAZEBO 构建中实现。
 * 头文件使用前向声明，普通相机/视频构建不需要包含 Gazebo 头文件。
 */
#pragma once

#include "FrameSource.h"

namespace gz { namespace msgs { class Image; } }

namespace vision {
/// 支持 8 位 RGB/BGR/RGBA/BGRA/灰度；包含行末 padding。失败写 err，不保留旧输出。
bool decodeGazeboImage(const gz::msgs::Image& message, cv::Size expected,
                       Frame& out, std::string& err);

/// 创建时仅订阅，read 等待首帧/下一帧；创建失败返回空指针并写 err。
std::unique_ptr<FrameSource> makeGazeboFrameSource(const VisionConfig& cfg, std::string& err);
}  // namespace vision
