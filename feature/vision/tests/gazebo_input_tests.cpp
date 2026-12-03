/**
 * Gazebo 输入边界回归：不启动 Gazebo 世界，使用本机 Transport 发布测试图像。
 * 输入：内部构造带 padding 的像素、不同通道格式、异常消息及倒退的仿真时间。
 * 步骤：检查解码颜色/内存所有权/长度校验，再通过 FrameSource 工厂验证订阅、超时与时间重置。
 * 输出：正常打印 PASS 返回 0；异常返回 1。仅在 VISION_WITH_GAZEBO=ON 时构建。
 * 本测试使用独立 GZ_PARTITION，不访问真实相机，不读取 Gazebo 世界真值。
 */
#include "GazeboFrameSource.h"

#include <gz/msgs/image.pb.h>
#include <gz/transport/Node.hh>

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {
void require(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error(message);
}
gz::msgs::Image rgbImage() {
    gz::msgs::Image image;
    image.set_width(2);
    image.set_height(2);
    image.set_step(8);  // 每行两个 RGB 像素，加两个 padding 字节。
    image.set_pixel_format_type(gz::msgs::RGB_INT8);
    const unsigned char pixels[] = {200,60,40, 1,2,3, 255,255, 4,5,6, 7,8,9, 255,255};
    image.set_data(pixels, sizeof(pixels));
    image.mutable_header()->mutable_stamp()->set_sec(1);
    image.mutable_header()->mutable_stamp()->set_nsec(234567890);
    return image;
}
}

int main() {
    try {
        vision::Frame frame;
        std::string error;
        auto image = rgbImage();
        require(vision::decodeGazeboImage(image, {2,2}, frame, error), error);
        require(frame.bgr.at<cv::Vec3b>(0,0) == cv::Vec3b(40,60,200), "RGB/BGR 通道顺序错误");
        require(frame.bgr.at<cv::Vec3b>(1,0) == cv::Vec3b(6,5,4), "未正确处理行跨度");
        require(frame.stampNs == 1234567890LL && !frame.groundTruth.valid, "时间或真值字段错误");
        image.clear_data();
        require(frame.bgr.at<cv::Vec3b>(0,0) == cv::Vec3b(40,60,200), "图像引用了消息临时内存");

        for (const auto format : {gz::msgs::BGR_INT8, gz::msgs::RGBA_INT8,
                                  gz::msgs::BGRA_INT8, gz::msgs::L_INT8}) {
            image = rgbImage();
            image.set_width(1); image.set_height(1); image.set_pixel_format_type(format);
            const bool rgba = format == gz::msgs::RGBA_INT8 || format == gz::msgs::BGRA_INT8;
            const int channels = format == gz::msgs::L_INT8 ? 1 : rgba ? 4 : 3;
            image.set_step(channels);
            const unsigned char pixels[] = {10,20,30,255};
            image.set_data(pixels, channels);
            require(vision::decodeGazeboImage(image, {1,1}, frame, error), error);
            const auto expected = format == gz::msgs::L_INT8 ? cv::Vec3b(10,10,10) :
                format == gz::msgs::RGBA_INT8 ? cv::Vec3b(30,20,10) : cv::Vec3b(10,20,30);
            require(frame.bgr.at<cv::Vec3b>(0,0) == expected, "通道转换错误");
        }
        // 错误输入不能返回上一张有效图或静默截断。
        for (int bad = 0; bad < 6; ++bad) {
            image = rgbImage();
            if (bad == 0) image.set_step(5);
            if (bad == 1) image.set_data("short");
            if (bad == 2) image.clear_header();
            if (bad == 3) image.mutable_header()->mutable_stamp()->set_nsec(1000000000);
            if (bad == 4) image.set_pixel_format_type(gz::msgs::R_FLOAT32);
            if (bad == 5) image.set_width(3);
            require(!vision::decodeGazeboImage(image, {2,2}, frame, error) && frame.bgr.empty() && !error.empty(),
                    "未拒绝不合法图像消息");
        }

        auto cfg = vision::defaultVisionConfig();
        cfg.runtime.source = "gazebo";
        cfg.camera.width = cfg.camera.height = 2;
        cfg.gazebo.topic = "/vision_input_test/camera";
        cfg.gazebo.waitTimeoutMs = 200;
        auto source = vision::FrameSource::create(cfg, error);
        require(source != nullptr, error);
        gz::transport::Node node;
        auto publisher = node.Advertise<gz::msgs::Image>(cfg.gazebo.topic);
        for (int attempt = 0; attempt < 100 && !publisher.HasConnections(); ++attempt)
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        require(publisher.HasConnections(), "Transport 发布订阅未建立连接");
        image = rgbImage();
        require(publisher.Publish(image) && source->read(frame), "首帧接收失败");
        require(frame.index == 0 && frame.stampNs == 1234567890LL, "首帧索引或时间错误");
        bool timedOut = false;
        try { source->read(frame); } catch (const std::runtime_error&) { timedOut = true; }
        require(timedOut, "没有新帧时必须等待并超时，不能重复输出旧图");
        image.mutable_header()->mutable_stamp()->set_sec(0);
        image.mutable_header()->mutable_stamp()->set_nsec(0);
        require(publisher.Publish(image) && source->read(frame), "仿真重置后未接收新帧");
        require(frame.index == 1 && frame.stampNs == 0 && !frame.groundTruth.valid,
                "仿真零时间戳应传给流水线处理，不能换成墙钟或真值");
        std::cout << "GAZEBO INPUT PASS\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "GAZEBO INPUT FAIL: " << error.what() << '\n';
        return 1;
    }
}
