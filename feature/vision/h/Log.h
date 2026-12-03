/**
 * 轻量日志工具：按等级筛选并写入标准错误流。
 * 【职责与使用流程】
 *   1. 不读取 JSON；主程序将 runtime.verbose 直接传给 setLevel 设置等级上限。
 *   2. Error=0、Warn=1、Info=2、Debug=3；仅输出等级不高于上限的消息，默认上限为 Info。
 *   3. write 先筛选，再以互斥锁保护一条消息的完整输出，附加等级和模块 tag，并格式化可变参数。
 *   4. VLOG_ERROR/WARN/INFO/DEBUG 宏让调用点统一写法；输出在 stderr，正常 JSON 结果通常在 stdout。
 *   5. 等级 0 仍输出错误，1 输出错误/警告，2 加信息，3 加调试；不代表“0 完全静默”。
 * 【接口与实现】
 *   本文件声明共享类型和接口；具体算法见同名 cpp（Log 为头文件内实现）。
 */

#pragma once

#include <cstdio>
#include <cstdarg>
#include <mutex>
#include <string>

namespace vision {

enum class LogLevel : int { Error = 0, Warn = 1, Info = 2, Debug = 3 };

class Log {
public:
    static void setLevel(int level) { levelRef() = level; }
    static int level() { return levelRef(); }

    static void write(LogLevel lvl, const char* tag, const char* fmt, ...) {
        // 在加锁前跳过不需要的日志；锁覆盖整条消息，避免并发消息互相穿插。
        if (static_cast<int>(lvl) > levelRef()) return;
        std::lock_guard<std::mutex> lock(mutex());
        std::fprintf(stderr, "[%s] ", levelName(lvl));
        std::fprintf(stderr, "%-10s ", tag);
        // 可变参数按 printf 风格格式化；调用者应让占位符与参数类型匹配。
        va_list ap;
        va_start(ap, fmt);
        std::vfprintf(stderr, fmt, ap);
        va_end(ap);
        std::fputc('\n', stderr);
    }

private:
    static int& levelRef() {
        static int lvl = static_cast<int>(LogLevel::Info);
        return lvl;
    }
    static std::mutex& mutex() {
        static std::mutex m;
        return m;
    }
    static const char* levelName(LogLevel lvl) {
        switch (lvl) {
            case LogLevel::Error: return "E";
            case LogLevel::Warn: return "W";
            case LogLevel::Info: return "I";
            case LogLevel::Debug: return "D";
        }
        return "?";
    }
};

}  // namespace vision

#define VLOG_ERROR(tag, ...) ::vision::Log::write(::vision::LogLevel::Error, tag, __VA_ARGS__)
#define VLOG_WARN(tag, ...) ::vision::Log::write(::vision::LogLevel::Warn, tag, __VA_ARGS__)
#define VLOG_INFO(tag, ...) ::vision::Log::write(::vision::LogLevel::Info, tag, __VA_ARGS__)
#define VLOG_DEBUG(tag, ...) ::vision::Log::write(::vision::LogLevel::Debug, tag, __VA_ARGS__)
