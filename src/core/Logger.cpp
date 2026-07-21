/**
 * @file Logger.cpp
 * @brief Implementation of the logging subsystem declared in Logger.hpp.
 */
#include "mtk/core/Logger.hpp"
#include "mtk/core/Platform.hpp"

#include <cstdio>
#include <ctime>

namespace mtk {

std::string_view toString(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Debug:   return "DEBUG";
        case LogLevel::Info:    return "INFO ";
        case LogLevel::Warning: return "WARN ";
        case LogLevel::Error:   return "ERROR";
        case LogLevel::Off:     return "OFF  ";
    }
    return "?????";
}

namespace {

/**
 * @brief Format a time_point as "YYYY-MM-DD HH:MM:SS.mmm" in local time.
 *
 * Uses the thread-safe localtime_r/localtime_s variants per platform so
 * concurrent loggers never race on the shared std::tm returned by localtime().
 */
std::string formatTimestamp(std::chrono::system_clock::time_point tp) {
    using namespace std::chrono;
    const auto secs = time_point_cast<seconds>(tp);
    const auto ms   = duration_cast<milliseconds>(tp - secs).count();
    const std::time_t t = system_clock::to_time_t(tp);

    std::tm tmv{};
#if MTK_PLATFORM_WINDOWS
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif

    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d.%03lld",
                  tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday,
                  tmv.tm_hour, tmv.tm_min, tmv.tm_sec,
                  static_cast<long long>(ms));
    return std::string(buf);
}

/// @brief ANSI colour escape for a level, or "" when colour is disabled.
const char* colorFor(LogLevel level) {
    switch (level) {
        case LogLevel::Debug:   return "\x1b[90m"; // bright black
        case LogLevel::Info:    return "\x1b[0m";  // default
        case LogLevel::Warning: return "\x1b[33m"; // yellow
        case LogLevel::Error:   return "\x1b[31m"; // red
        default:                return "\x1b[0m";
    }
}

} // namespace

// --------------------------------------------------------------------------
// ConsoleSink
// --------------------------------------------------------------------------
ConsoleSink::ConsoleSink(bool useColor) : m_useColor(useColor) {}

void ConsoleSink::write(const LogRecord& record) {
    // Errors and warnings go to stderr; the rest to stdout, so tools can
    // separate diagnostic noise from significant events via redirection.
    std::FILE* out = (record.level >= LogLevel::Warning) ? stderr : stdout;

    const std::string ts = formatTimestamp(record.timestamp);
    const char* color = m_useColor ? colorFor(record.level) : "";
    const char* reset = m_useColor ? "\x1b[0m" : "";

    if (record.category.empty()) {
        std::fprintf(out, "%s%s [%.*s] %s%s\n", color, ts.c_str(),
                     static_cast<int>(toString(record.level).size()),
                     toString(record.level).data(), record.message.c_str(), reset);
    } else {
        std::fprintf(out, "%s%s [%.*s] (%s) %s%s\n", color, ts.c_str(),
                     static_cast<int>(toString(record.level).size()),
                     toString(record.level).data(), record.category.c_str(),
                     record.message.c_str(), reset);
    }
}

// --------------------------------------------------------------------------
// FileSink
// --------------------------------------------------------------------------
FileSink::FileSink(const std::string& path) {
    // Append mode preserves logs across runs; failure leaves m_handle null and
    // the sink silently inert, honouring the never-crash policy.
    m_handle = std::fopen(path.c_str(), "ab");
}

FileSink::~FileSink() {
    if (m_handle) {
        std::fclose(static_cast<std::FILE*>(m_handle));
    }
}

void FileSink::write(const LogRecord& record) {
    if (!m_handle) return;
    auto* f = static_cast<std::FILE*>(m_handle);
    const std::string ts = formatTimestamp(record.timestamp);
    if (record.category.empty()) {
        std::fprintf(f, "%s [%.*s] %s\n", ts.c_str(),
                     static_cast<int>(toString(record.level).size()),
                     toString(record.level).data(), record.message.c_str());
    } else {
        std::fprintf(f, "%s [%.*s] (%s) %s\n", ts.c_str(),
                     static_cast<int>(toString(record.level).size()),
                     toString(record.level).data(), record.category.c_str(),
                     record.message.c_str());
    }
}

void FileSink::flush() {
    if (m_handle) std::fflush(static_cast<std::FILE*>(m_handle));
}

// --------------------------------------------------------------------------
// Logger
// --------------------------------------------------------------------------
void Logger::addSink(std::shared_ptr<ILogSink> sink) {
    if (!sink) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    m_sinks.push_back(std::move(sink));
}

void Logger::log(LogLevel level, std::string message, std::string category) {
    // Lock-free early-out: the common case where the message is filtered pays
    // only one atomic load and no allocation of a LogRecord.
    if (levelToInt(level) < m_level.load(std::memory_order_relaxed)) {
        return;
    }

    LogRecord record{level, std::chrono::system_clock::now(),
                     std::move(message), std::move(category)};

    // The mutex serialises writes so interleaved records stay line-atomic and
    // the sink vector is not mutated mid-iteration.
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& sink : m_sinks) {
        sink->write(record);
    }
}

void Logger::flush() {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& sink : m_sinks) {
        sink->flush();
    }
}

} // namespace mtk
