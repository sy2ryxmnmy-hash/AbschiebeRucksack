/**
 * @file LogBufferSink.cpp
 * @brief Implementation of the GUI log ring-buffer sink.
 */
#include "mtk/gui/LogBufferSink.hpp"

#include <cstdio>
#include <ctime>

namespace mtk {

namespace {
/// @brief Format just the wall-clock time "HH:MM:SS" for compact log rows.
std::string shortTime(std::chrono::system_clock::time_point tp) {
    const std::time_t t = std::chrono::system_clock::to_time_t(tp);
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
    return std::string(buf);
}
} // namespace

void LogBufferSink::write(const LogRecord& record) {
    std::string text = record.category.empty()
        ? record.message
        : "(" + record.category + ") " + record.message;

    std::lock_guard<std::mutex> lock(m_mutex);
    m_lines.push_back({record.level, shortTime(record.timestamp), std::move(text)});
    while (m_lines.size() > m_capacity) {
        m_lines.pop_front();
    }
}

std::vector<LogLine> LogBufferSink::snapshot() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return {m_lines.begin(), m_lines.end()};
}

void LogBufferSink::clear() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_lines.clear();
}

bool LogBufferSink::exportTo(const std::string& path) const {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& line : m_lines) {
        std::fprintf(f, "%s [%.*s] %s\n", line.time.c_str(),
                     static_cast<int>(toString(line.level).size()),
                     toString(line.level).data(), line.text.c_str());
    }
    std::fclose(f);
    return true;
}

} // namespace mtk
