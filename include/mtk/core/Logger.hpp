/**
 * @file Logger.hpp
 * @brief Thread-safe, sink-based logging subsystem.
 *
 * Design goals:
 *  - No global state: a Logger is an object owned by the application. Modules
 *    receive it by reference (dependency injection), satisfying the toolkit's
 *    "no global variables" rule.
 *  - Level filtering: messages below the active LogLevel are discarded cheaply.
 *  - Pluggable sinks: the same log stream fans out to a console sink, a rotating
 *    file sink, and (later) an in-GUI ring-buffer sink for the Log window.
 *  - Thread-safe: background workers (file loader, scanners) log concurrently.
 *
 * @copyright MIT
 */
#ifndef MTK_CORE_LOGGER_HPP
#define MTK_CORE_LOGGER_HPP

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace mtk {

/**
 * @brief Severity levels, ordered from most to least verbose.
 *
 * The numeric ordering matters: a Logger with level Warning emits Warning and
 * Error but suppresses Info and Debug.
 */
enum class LogLevel {
    Debug = 0, ///< Fine-grained diagnostic detail.
    Info,      ///< Normal operational messages.
    Warning,   ///< Recoverable problems worth attention.
    Error,     ///< Failures that abort an operation.
    Off        ///< Disables all logging (used only as a filter threshold).
};

/// @brief Short, fixed-width name of a level for aligned log columns.
[[nodiscard]] std::string_view toString(LogLevel level) noexcept;

/**
 * @brief One fully-formed log record handed to every sink.
 *
 * Records are assembled once by the Logger and shared (by const reference)
 * with each sink, so formatting cost is paid a single time.
 */
struct LogRecord {
    LogLevel                              level;     ///< Severity.
    std::chrono::system_clock::time_point timestamp; ///< When it was logged.
    std::string                           message;   ///< The formatted text.
    std::string                           category;  ///< Optional subsystem tag.
};

/**
 * @brief Abstract destination for log records.
 *
 * Implementations must be safe to call from the Logger while it holds its
 * internal mutex; they should not call back into the Logger.
 */
class ILogSink {
public:
    virtual ~ILogSink() = default;

    /// @brief Consume one record (write to console, file, buffer, ...).
    virtual void write(const LogRecord& record) = 0;

    /// @brief Flush any buffered output. Default: no-op.
    virtual void flush() {}
};

/**
 * @brief Sink that writes coloured, human-readable lines to stderr/stdout.
 */
class ConsoleSink final : public ILogSink {
public:
    /// @param useColor Emit ANSI colour codes (auto-disable when redirected).
    explicit ConsoleSink(bool useColor = true);
    void write(const LogRecord& record) override;

private:
    bool m_useColor;
};

/**
 * @brief Sink that appends records to a UTF-8 text file.
 *
 * Opens the file in append mode so multiple runs accumulate. The owning Logger
 * serialises calls, so no additional locking is needed here.
 */
class FileSink final : public ILogSink {
public:
    /**
     * @brief Open (or create) the log file.
     * @param path Filesystem path; parent directory must exist.
     * @throws Nothing — on failure the sink becomes inert and reports via
     *         isOpen(), keeping the "never crash" contract.
     */
    explicit FileSink(const std::string& path);
    ~FileSink() override;

    void write(const LogRecord& record) override;
    void flush() override;

    /// @return true if the backing file opened successfully.
    [[nodiscard]] bool isOpen() const noexcept { return m_handle != nullptr; }

private:
    void* m_handle{nullptr}; ///< Opaque FILE* (avoids leaking <cstdio> here).
};

/**
 * @brief Central logging hub. Fans one message out to all attached sinks.
 *
 * Copyable is disabled; share a single Logger by reference or std::shared_ptr.
 */
class Logger {
public:
    Logger() = default;
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    /**
     * @brief Attach a sink. Ownership is transferred to the Logger.
     * @param sink The sink to add; ignored if null.
     */
    void addSink(std::shared_ptr<ILogSink> sink);

    /// @brief Set the minimum level that will be emitted.
    void setLevel(LogLevel level) noexcept { m_level.store(levelToInt(level)); }

    /// @return The current minimum level.
    [[nodiscard]] LogLevel level() const noexcept {
        return static_cast<LogLevel>(m_level.load());
    }

    /**
     * @brief Log a pre-formatted message at @p level.
     * @param level    Severity of the message.
     * @param message  The text (already formatted by the caller).
     * @param category Optional subsystem tag (e.g. "parser").
     *
     * Cheaply returns if @p level is below the active threshold.
     */
    void log(LogLevel level, std::string message, std::string category = {});

    // Convenience wrappers.
    void debug(std::string msg, std::string cat = {})   { log(LogLevel::Debug,   std::move(msg), std::move(cat)); }
    void info(std::string msg, std::string cat = {})    { log(LogLevel::Info,    std::move(msg), std::move(cat)); }
    void warning(std::string msg, std::string cat = {}) { log(LogLevel::Warning, std::move(msg), std::move(cat)); }
    void error(std::string msg, std::string cat = {})   { log(LogLevel::Error,   std::move(msg), std::move(cat)); }

    /// @brief Flush every attached sink.
    void flush();

private:
    static int levelToInt(LogLevel l) noexcept { return static_cast<int>(l); }

    // std::atomic<int> lets the hot-path level check run lock-free.
    std::atomic<int>                        m_level{levelToInt(LogLevel::Info)};
    std::mutex                              m_mutex;   ///< Guards m_sinks + ordering.
    std::vector<std::shared_ptr<ILogSink>>  m_sinks;
};

} // namespace mtk

#endif // MTK_CORE_LOGGER_HPP
