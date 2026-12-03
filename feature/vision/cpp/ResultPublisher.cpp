/**
 * 结果输出适配：将上层已组装的 JSON 行送到终端、文件或 UDP。
 * 【输入参数】
 *   makeSink 读取 publisher.stdout、file、udpHost、udpPort；publish 接收一条 JSON 文本。
 *   本文件不接收图像、不解析定位参数，也不决定 pose/target/object 的业务字段。
 * 【实现步骤】
 *   1. 按配置创建接收端并放入 CompositeSink；至少配置一个接收端才能继续。
 *   2. open 打开文件（追加模式）或创建 IPv4 UDP socket；组合端至少有一个成功即可。
 *   3. publish 向各端分发：stdout/file 每条补换行并刷新，UDP 每条作为一个数据报发送。
 *   4. 析构时关闭文件/socket；小型 JSON 工具负责数值格式及字符串转义。
 * 【提供结果】
 *   终端/文件得到 JSON Lines，UDP 得到不带补充换行的原始 JSON 数据报。
 *   非有限数值序列化为 null，避免生成 NaN/Inf 这类非法 JSON 数字。
 * 【使用限制】
 *   UDP 为尽力发送，无握手、确认和重传；open 成功不代表远端在线或域名一定可解析。
 *   发送返回值未对上层报告；文件父目录需预先存在；当前没有 TCP 实现。
 */

#include "ResultPublisher.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdio>
#include <cmath>
#include <cstring>

#include "Log.h"

namespace vision {
namespace {
constexpr const char* kTag = "publish";
}

void StdoutSink::publish(const std::string& jsonLine) {
    std::fwrite(jsonLine.data(), 1, jsonLine.size(), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

FileSink::~FileSink() {
    if (fp_) std::fclose(fp_);
}

// 追加模式保留已有结果；不自动创建父目录，文件打开失败通过 err 返回。
bool FileSink::open(std::string& err) {
    if (fp_) return true;
    fp_ = std::fopen(path_.c_str(), "a");
    if (fp_ == nullptr) {
        err = "无法写入结果文件: " + path_;
        return false;
    }
    return true;
}

void FileSink::publish(const std::string& jsonLine) {
    if (fp_ == nullptr) return;
    std::fwrite(jsonLine.data(), 1, jsonLine.size(), fp_);
    std::fputc('\n', fp_);
    std::fflush(fp_);
}

UdpSink::~UdpSink() {
    if (fd_ >= 0) ::close(fd_);
}

// 这里只创建本地 socket，没有与接收端建立连接或验证其在线状态。
bool UdpSink::open(std::string& err) {
    if (port_ <= 0) {
        err = "UDP 端口未配置（publisher.udpPort=0），跳过";
        return false;
    }
    fd_ = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (fd_ < 0) {
        err = "UDP socket 创建失败";
        return false;
    }
    VLOG_INFO(kTag, "udp sink -> %s:%d (尚未发送握手包)", host_.c_str(), port_);
    return true;
}

void UdpSink::publish(const std::string& jsonLine) {
    if (fd_ < 0) return;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port_));
    // 优先解析 IPv4 文本；主机名每条消息都做 DNS 查询，查询失败则放弃这条消息。
    if (::inet_pton(AF_INET, host_.c_str(), &addr.sin_addr) != 1) {
        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        addrinfo* res = nullptr;
        if (::getaddrinfo(host_.c_str(), nullptr, &hints, &res) != 0 || res == nullptr) return;
        addr.sin_addr = reinterpret_cast<sockaddr_in*>(res->ai_addr)->sin_addr;
        ::freeaddrinfo(res);
    }
    ::sendto(fd_, jsonLine.data(), jsonLine.size(), 0, reinterpret_cast<sockaddr*>(&addr),
             sizeof(addr));
}

// 采用至少一个输出端可用的策略；其他端失败只记录警告，不能据此认为所有通道可用。
bool CompositeSink::open(std::string& err) {
    bool anyOk = false;
    for (auto& s : sinks_) {
        std::string sub;
        if (s->open(sub)) {
            anyOk = true;
            VLOG_INFO(kTag, "sink %s 已启用", s->describe().c_str());
        } else {
            VLOG_WARN(kTag, "sink %s 未启用: %s", s->describe().c_str(), sub.c_str());
        }
    }
    if (!anyOk) {
        err = "没有任何可用的结果接收端";
        return false;
    }
    return true;
}

void CompositeSink::publish(const std::string& jsonLine) {
    for (auto& s : sinks_) s->publish(jsonLine);
}

std::string CompositeSink::describe() const {
    std::string out;
    for (size_t i = 0; i < sinks_.size(); ++i) {
        if (i) out += "+";
        out += sinks_[i]->describe();
    }
    return out.empty() ? "none" : out;
}

std::unique_ptr<IResultSink> makeSink(const PublisherConfig& cfg, std::string& err) {
    auto composite = std::make_unique<CompositeSink>();
    if (cfg.toStdout) composite->add(std::make_unique<StdoutSink>());
    if (!cfg.file.empty()) composite->add(std::make_unique<FileSink>(cfg.file));
    if (cfg.udpPort > 0) composite->add(std::make_unique<UdpSink>(cfg.udpHost, cfg.udpPort));
    if (composite->empty()) {
        err = "publisher 未启用任何接收端（至少打开 stdout）";
        return nullptr;
    }
    return composite;
}

std::string jsonNumber(double value, int precision) {
    if (!std::isfinite(value)) return "null";
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", precision, value);
    return std::string(buf);
}

std::string jsonBool(bool value) { return value ? "true" : "false"; }

// 对引号、反斜线与控制字符转义，防止标签/路径内容破坏 JSON 文本结构。
std::string jsonString(const std::string& value) {
    std::string out;
    out.reserve(value.size() + 2);
    out.push_back('"');
    for (char c : value) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(c);
                }
        }
    }
    out.push_back('"');
    return out;
}

}  // namespace vision
