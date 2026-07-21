/**
 * @file StringScanner.hpp
 * @brief Extracts printable ASCII and UTF-16LE strings from raw memory.
 *
 * String extraction is a staple of memory forensics: URLs, file paths, command
 * lines, and registry keys all surface as readable strings inside a dump. The
 * scanner walks a byte span and emits runs of printable characters that meet a
 * configurable minimum length, tagging each with its encoding and file offset.
 *
 * @copyright MIT
 */
#ifndef MTK_ANALYSIS_STRINGSCANNER_HPP
#define MTK_ANALYSIS_STRINGSCANNER_HPP

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace mtk {

/// @brief Character encoding a string was recovered from.
enum class StringEncoding {
    Ascii,   ///< 7-bit printable ASCII, one byte per character.
    Utf16le  ///< UTF-16 little-endian (common in Windows structures).
};

/// @brief Short label for an encoding, for tables and reports.
[[nodiscard]] const char* toString(StringEncoding enc) noexcept;

/// @brief One recovered string and where it was found.
struct FoundString {
    std::uint64_t  offset;   ///< Byte offset of the first character in the dump.
    StringEncoding encoding; ///< How the bytes were decoded.
    std::string    text;     ///< The decoded text (UTF-16 folded to Latin-1/UTF-8).
};

/// @brief Tunable parameters for a scan.
struct StringScanOptions {
    std::size_t minLength{4};   ///< Shortest run to report (in characters).
    bool        scanAscii{true};   ///< Enable ASCII extraction.
    bool        scanUtf16{true};   ///< Enable UTF-16LE extraction.
    std::size_t maxResults{0};  ///< 0 = unlimited; otherwise stop after N hits.
};

/**
 * @brief Stateless string extractor. Cheap to construct; holds only options.
 */
class StringScanner {
public:
    /// @param options Scan configuration (min length, encodings, cap).
    explicit StringScanner(StringScanOptions options = {}) : m_options(options) {}

    /**
     * @brief Scan a byte range and return every qualifying string.
     * @param bytes     The memory to scan (typically a MappedFile view).
     * @param baseOffset File offset corresponding to bytes[0], so reported
     *                   offsets are absolute within the dump.
     * @return All matches in ascending offset order.
     *
     * Complexity: O(n) over the input; a single forward pass handles ASCII,
     * while UTF-16 is detected by the interleaved-zero-byte heuristic.
     */
    [[nodiscard]] std::vector<FoundString>
    scan(std::span<const std::uint8_t> bytes, std::uint64_t baseOffset = 0) const;

    /// @return The active options.
    [[nodiscard]] const StringScanOptions& options() const noexcept { return m_options; }

private:
    StringScanOptions m_options;
};

} // namespace mtk

#endif // MTK_ANALYSIS_STRINGSCANNER_HPP
