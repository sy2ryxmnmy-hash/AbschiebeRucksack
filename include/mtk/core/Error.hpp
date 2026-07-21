/**
 * @file Error.hpp
 * @brief Error-handling primitives for the Memory Forensics Toolkit.
 *
 * The toolkit follows a "never crash" policy. Instead of throwing across
 * module boundaries or returning bare error codes, fallible operations return
 * a mtk::Result<T> that carries either a value or a rich mtk::Error. This makes
 * error propagation explicit, allocation-free on the happy path, and easy to
 * surface in the GUI.
 *
 * @copyright MIT
 */
#ifndef MTK_CORE_ERROR_HPP
#define MTK_CORE_ERROR_HPP

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace mtk {

/**
 * @brief Stable, machine-readable classification of a failure.
 *
 * Codes are grouped by subsystem so callers can react programmatically
 * (e.g. retry on IoError, abort on ParseError) without string matching.
 */
enum class ErrorCode {
    Ok = 0,          ///< No error (used internally; never stored in an Error).
    Unknown,         ///< Unclassified failure.
    InvalidArgument, ///< A caller-supplied argument was invalid.
    OutOfRange,      ///< An offset/length exceeded the backing buffer.
    NotFound,        ///< A requested item does not exist.
    IoError,         ///< Filesystem or device I/O failed.
    PermissionDenied,///< The OS refused access to a resource.
    ParseError,      ///< Structured data (PE/ELF/dump) was malformed.
    OutOfMemory,     ///< An allocation or mapping failed.
    Unsupported,     ///< The operation is not implemented for this input.
    Corrupted,       ///< Data integrity check failed.
    Cancelled        ///< A cooperative cancellation was requested.
};

/**
 * @brief Human-readable name of an ErrorCode, for logs and reports.
 * @param code The code to stringify.
 * @return A static, null-terminated string; never allocates.
 */
[[nodiscard]] constexpr std::string_view toString(ErrorCode code) noexcept {
    switch (code) {
        case ErrorCode::Ok:               return "Ok";
        case ErrorCode::Unknown:          return "Unknown";
        case ErrorCode::InvalidArgument:  return "InvalidArgument";
        case ErrorCode::OutOfRange:       return "OutOfRange";
        case ErrorCode::NotFound:         return "NotFound";
        case ErrorCode::IoError:          return "IoError";
        case ErrorCode::PermissionDenied: return "PermissionDenied";
        case ErrorCode::ParseError:       return "ParseError";
        case ErrorCode::OutOfMemory:      return "OutOfMemory";
        case ErrorCode::Unsupported:      return "Unsupported";
        case ErrorCode::Corrupted:        return "Corrupted";
        case ErrorCode::Cancelled:        return "Cancelled";
    }
    return "Unknown";
}

/**
 * @brief A failure value: a code plus an optional human-facing message.
 *
 * Error is cheap to move and safe to copy. The message is meant for a human
 * (log line, tooltip, report), while the code is meant for control flow.
 */
class Error {
public:
    Error() = default;

    /**
     * @brief Construct from a code and an optional descriptive message.
     * @param code    Machine-readable classification.
     * @param message Human-readable context (copied).
     */
    explicit Error(ErrorCode code, std::string message = {})
        : m_code(code), m_message(std::move(message)) {}

    /// @return The machine-readable code.
    [[nodiscard]] ErrorCode code() const noexcept { return m_code; }

    /// @return The human-readable message (possibly empty).
    [[nodiscard]] const std::string& message() const noexcept { return m_message; }

    /**
     * @brief Compose a one-line description: "<Code>: <message>".
     * @return A freshly allocated string suitable for logging.
     */
    [[nodiscard]] std::string describe() const {
        std::string out(toString(m_code));
        if (!m_message.empty()) {
            out += ": ";
            out += m_message;
        }
        return out;
    }

private:
    ErrorCode   m_code{ErrorCode::Unknown};
    std::string m_message;
};

/**
 * @brief A value-or-error container, similar in spirit to std::expected.
 *
 * We ship our own instead of std::expected so the toolkit builds on
 * compilers/stdlibs where <expected> is unavailable, while keeping an
 * ergonomic, allocation-free-on-success interface.
 *
 * Usage:
 * @code
 *   Result<std::size_t> r = parser.read(offset, buf);
 *   if (!r) { log(r.error()); return; }
 *   use(*r);
 * @endcode
 *
 * @tparam T The success value type. Use Result<void>-like patterns via
 *           std::monostate if there is no value (see the Status alias).
 */
template <typename T>
class [[nodiscard]] Result {
public:
    /// @brief Construct a success result from a value.
    Result(T value) : m_data(std::move(value)) {} // NOLINT(google-explicit-constructor)

    /// @brief Construct a failure result from an Error.
    Result(Error error) : m_data(std::move(error)) {} // NOLINT(google-explicit-constructor)

    /// @return true if the result holds a value.
    [[nodiscard]] bool hasValue() const noexcept {
        return std::holds_alternative<T>(m_data);
    }

    /// @return true if the result holds a value (explicit bool conversion).
    explicit operator bool() const noexcept { return hasValue(); }

    /// @return Mutable reference to the value; UB if !hasValue().
    [[nodiscard]] T& value() & { return std::get<T>(m_data); }
    /// @return Const reference to the value; UB if !hasValue().
    [[nodiscard]] const T& value() const& { return std::get<T>(m_data); }
    /// @return Rvalue reference to the value; UB if !hasValue().
    [[nodiscard]] T&& value() && { return std::get<T>(std::move(m_data)); }

    /// @return The value if present, otherwise @p fallback.
    [[nodiscard]] T valueOr(T fallback) const& {
        return hasValue() ? std::get<T>(m_data) : std::move(fallback);
    }

    /// @return The stored Error; UB if hasValue().
    [[nodiscard]] const Error& error() const& { return std::get<Error>(m_data); }

    // Convenience pointer-like access mirroring std::optional/std::expected.
    [[nodiscard]] T& operator*() & { return value(); }
    [[nodiscard]] const T& operator*() const& { return value(); }
    [[nodiscard]] T* operator->() { return &value(); }
    [[nodiscard]] const T* operator->() const { return &value(); }

private:
    std::variant<T, Error> m_data;
};

/**
 * @brief Result specialisation for operations that produce no value.
 *
 * Status is either "ok" or an Error. Prefer this over Result<bool> so success
 * and failure are unambiguous at the call site.
 */
class [[nodiscard]] Status {
public:
    /// @brief Construct a successful status.
    Status() = default;

    /// @brief Construct a failed status from an Error.
    Status(Error error) : m_error(std::move(error)) {} // NOLINT(google-explicit-constructor)

    /// @return true on success.
    [[nodiscard]] bool ok() const noexcept { return !m_error.has_value(); }
    explicit operator bool() const noexcept { return ok(); }

    /// @return The stored Error; UB if ok().
    [[nodiscard]] const Error& error() const& { return *m_error; }

    /// @brief Factory for a successful status (reads clearly at call sites).
    static Status success() { return Status{}; }

private:
    std::optional<Error> m_error;
};

/**
 * @brief Build a failure Result<T> tersely: return makeError<T>(code, msg);
 */
template <typename T>
[[nodiscard]] Result<T> makeError(ErrorCode code, std::string message = {}) {
    return Result<T>(Error{code, std::move(message)});
}

} // namespace mtk

#endif // MTK_CORE_ERROR_HPP
