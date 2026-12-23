#pragma once

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>

namespace stretchctl {

enum class LogLevel {
    Debug,
    Info,
    Warn,
    Error
};

class Logger {
public:
    Logger() = default;
    void configure(std::filesystem::path log_file,
                   std::uint64_t max_bytes,
                   int max_files,
                   bool verbose_console);

    void set_verbose(bool verbose) noexcept { verbose_console_ = verbose; }
    bool is_verbose() const noexcept { return verbose_console_; }

    void log(LogLevel level, const std::string& message);
    void debug(const std::string& message) { log(LogLevel::Debug, message); }
    void info(const std::string& message) { log(LogLevel::Info, message); }
    void warn(const std::string& message) { log(LogLevel::Warn, message); }
    void error(const std::string& message) { log(LogLevel::Error, message); }

private:
    std::mutex mutex_;
    std::filesystem::path log_file_;
    std::uint64_t max_bytes_ = 1048576;
    int max_files_ = 5;
    bool verbose_console_ = false;
    bool configured_ = false;

    void rotate_if_needed();
    static const char* level_tag(LogLevel level) noexcept;
};

} // namespace stretchctl
