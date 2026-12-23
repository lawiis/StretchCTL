#include "stretchctl/logger.hpp"
#include "stretchctl/types.hpp"

#include <fstream>
#include <iostream>

namespace stretchctl {

void Logger::configure(std::filesystem::path log_file,
                       std::uint64_t max_bytes,
                       int max_files,
                       bool verbose_console) {
    std::lock_guard<std::mutex> lock(mutex_);
    log_file_ = std::move(log_file);
    max_bytes_ = max_bytes > 4096 ? max_bytes : 4096;
    max_files_ = max_files > 1 ? max_files : 1;
    verbose_console_ = verbose_console;
    configured_ = !log_file_.empty();
}

const char* Logger::level_tag(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO";
        case LogLevel::Warn:  return "WARN";
        case LogLevel::Error: return "ERROR";
    }
    return "INFO";
}

void Logger::rotate_if_needed() {
    if (!configured_) return;
    std::error_code ec;
    if (!std::filesystem::exists(log_file_, ec)) return;

    auto size = std::filesystem::file_size(log_file_, ec);
    if (ec || size < max_bytes_) return;

    // Delete oldest rotated file if it exists
    std::filesystem::path oldest = log_file_.string() + "." + std::to_string(max_files_);
    std::filesystem::remove(oldest, ec);

    for (int i = max_files_ - 1; i >= 1; --i) {
        std::filesystem::path src = log_file_.string() + "." + std::to_string(i);
        std::filesystem::path dst = log_file_.string() + "." + std::to_string(i + 1);
        if (std::filesystem::exists(src, ec)) {
            std::filesystem::rename(src, dst, ec);
        }
    }

    std::filesystem::path first_rotated = log_file_.string() + ".1";
    std::filesystem::rename(log_file_, first_rotated, ec);
}

void Logger::log(LogLevel level, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string line = "[" + current_iso8601_utc() + "] [" + level_tag(level) + "] " + message;

    if (verbose_console_) {
        std::cerr << line << '\n';
    }

    if (!configured_) return;

    rotate_if_needed();
    std::ofstream ofs(log_file_, std::ios::app);
    if (ofs) {
        ofs << line << '\n';
    }
}

} // namespace stretchctl
