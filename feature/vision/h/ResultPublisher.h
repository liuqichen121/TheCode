/**
 * 输出端接口与 JSON 基础序列化声明。
 * 【职责与使用流程】
 *   1. makeSink 输入 PublisherConfig，创建 stdout、追加文件及可选 IPv4 UDP 输出端。
 *   2. open 建立本地资源；publish 接收已序列化 JSON 文本；CompositeSink 将同一行分发给多个输出端。
 *   3. 输出内容由 Pipeline 决定；jsonNumber/jsonBool/jsonString 仅负责合法文本格式。
 *   4. open 返回 false 并填 err 代表初始化失败；组合端至少一个成功即可继续运行。
 *   5. UDP 无可靠到达保证；文件/socket 随对象析构关闭，当前没有 TCP 输出实现。
 * 【接口与实现】
 *   本文件声明共享类型和接口；具体算法见同名 cpp（Log 为头文件内实现）。
 */

#pragma once

#include <memory>
#include <cstdio>
#include <string>
#include <vector>

#include "VisionConfig.h"

namespace vision {

/// 结果发放抽象：现有 stdout/文件/UDP；新增协议需实现本接口并在工厂注册。
class IResultSink {
public:
    virtual ~IResultSink() = default;
    virtual bool open(std::string& err) = 0;
    /// 传入一条不带尾部换行的 JSON；当前接口不向调用者返回发送/写入错误。
    virtual void publish(const std::string& jsonLine) = 0;
    virtual std::string describe() const = 0;
};

class StdoutSink final : public IResultSink {
public:
    bool open(std::string&) override { return true; }
    void publish(const std::string& jsonLine) override;
    std::string describe() const override { return "stdout"; }
};

class FileSink final : public IResultSink {
public:
    explicit FileSink(std::string path) : path_(std::move(path)) {}
    ~FileSink() override;
    bool open(std::string& err) override;
    void publish(const std::string& jsonLine) override;
    std::string describe() const override { return "file:" + path_; }

private:
    std::string path_;
    std::FILE* fp_ = nullptr;
};

/// UDP 发送端（端口未定，port<=0 时不创建）。
class UdpSink final : public IResultSink {
public:
    UdpSink(std::string host, int port) : host_(std::move(host)), port_(port) {}
    ~UdpSink() override;
    bool open(std::string& err) override;
    void publish(const std::string& jsonLine) override;
    std::string describe() const override { return "udp:" + host_ + ":" + std::to_string(port_); }

private:
    std::string host_;
    int port_ = 0;
    int fd_ = -1;
};

/// 组合多个接收端（stdout + file + udp 可同时开）。
class CompositeSink final : public IResultSink {
public:
    void add(std::unique_ptr<IResultSink> sink) { sinks_.push_back(std::move(sink)); }
    bool empty() const { return sinks_.empty(); }
    bool open(std::string& err) override;
    void publish(const std::string& jsonLine) override;
    std::string describe() const override;

private:
    std::vector<std::unique_ptr<IResultSink>> sinks_;
};

std::unique_ptr<IResultSink> makeSink(const PublisherConfig& cfg, std::string& err);

/// JSON 小工具（不引入第三方库）。
std::string jsonNumber(double value, int precision = 4);
std::string jsonBool(bool value);
std::string jsonString(const std::string& value);

}  // namespace vision
