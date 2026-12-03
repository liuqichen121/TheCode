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
