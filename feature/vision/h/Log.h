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
        if (static_cast<int>(lvl) > levelRef()) return;
        std::lock_guard<std::mutex> lock(mutex());
        std::fprintf(stderr, "[%s] ", levelName(lvl));
        std::fprintf(stderr, "%-10s ", tag);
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
