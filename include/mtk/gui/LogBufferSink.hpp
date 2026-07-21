/**
 * @file LogBufferSink.hpp
 * @brief A log sink that retains recent records for display in the GUI.
 *
 * The existing Logger fans records out to sinks; this sink keeps the last N in
 * a thread-safe ring buffer so the ImGui "Log" panel can render them each
 * frame. It also supports exporting the buffer to disk.
 *
 * @copyright MIT
 */
#ifndef MTK_GUI_LOGBUFFERSINK_HPP
#define MTK_GUI_LOGBUFFERSINK_HPP

#include "mtk/core/Logger.hpp"

#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace mtk {

/// @brief A flattened, display-ready copy of a LogRecord.
struct LogLine {
    LogLevel    level;   ///< Severity (drives row colour).
    std::string time;    ///< Pre-formatted "HH:MM:SS" stamp.
    std::string text;    ///< Message (with optional category prefix).
};

/**
 * @brief Bounded, thread-safe sink for the GUI log panel.
 */
class LogBufferSink final : public ILogSink {
public:
    /// @param capacity Maximum number of lines retained (older ones drop off).
    explicit LogBufferSink(std::size_t capacity = 5000) : m_capacity(capacity) {}

    /// @brief Store a record (called from any thread by the Logger).
    void write(const LogRecord& record) override;

    /**
     * @brief Copy the current buffer for rendering.
     * @return A snapshot the caller can iterate without holding the lock.
     */
    [[nodiscard]] std::vector<LogLine> snapshot() const;

    /// @brief Empty the buffer.
    void clear();

    /**
     * @brief Write all retained lines to a text file.
     * @param path Destination path.
     * @return true on success.
     */
    [[nodiscard]] bool exportTo(const std::string& path) const;

private:
    mutable std::mutex   m_mutex;
    std::deque<LogLine>  m_lines;
    std::size_t          m_capacity;
};

} // namespace mtk

#endif // MTK_GUI_LOGBUFFERSINK_HPP
