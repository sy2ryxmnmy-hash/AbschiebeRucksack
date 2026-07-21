/**
 * @file StringScanner.cpp
 * @brief Implementation of the ASCII / UTF-16LE string extractor.
 */
#include "mtk/analysis/StringScanner.hpp"

namespace mtk {

const char* toString(StringEncoding enc) noexcept {
    switch (enc) {
        case StringEncoding::Ascii:  return "ASCII";
        case StringEncoding::Utf16le:return "UTF-16LE";
    }
    return "?";
}

namespace {

/// @brief True for bytes we treat as printable text (incl. tab).
inline bool isPrintable(std::uint8_t c) noexcept {
    return (c >= 0x20 && c <= 0x7E) || c == '\t';
}

} // namespace

std::vector<FoundString>
StringScanner::scan(std::span<const std::uint8_t> bytes, std::uint64_t baseOffset) const {
    std::vector<FoundString> out;
    const std::size_t n = bytes.size();
    const std::size_t minLen = m_options.minLength == 0 ? 1 : m_options.minLength;

    const auto capped = [&] {
        return m_options.maxResults != 0 && out.size() >= m_options.maxResults;
    };

    // --- ASCII pass -------------------------------------------------------
    // Accumulate a run of printable bytes; flush when it breaks or ends.
    if (m_options.scanAscii) {
        std::size_t runStart = 0;
        std::size_t runLen = 0;
        for (std::size_t i = 0; i < n && !capped(); ++i) {
            if (isPrintable(bytes[i])) {
                if (runLen == 0) runStart = i;
                ++runLen;
            } else {
                if (runLen >= minLen) {
                    out.push_back({baseOffset + runStart, StringEncoding::Ascii,
                                   std::string(reinterpret_cast<const char*>(&bytes[runStart]), runLen)});
                }
                runLen = 0;
            }
        }
        if (!capped() && runLen >= minLen) {
            out.push_back({baseOffset + runStart, StringEncoding::Ascii,
                           std::string(reinterpret_cast<const char*>(&bytes[runStart]), runLen)});
        }
    }

    // --- UTF-16LE pass ----------------------------------------------------
    // Heuristic: printable ASCII byte followed by 0x00 repeated. We fold the
    // low byte into the output string (sufficient for Latin-1 range, which is
    // where the vast majority of forensic artefacts live).
    if (m_options.scanUtf16) {
        std::size_t i = 0;
        while (i + 1 < n && !capped()) {
            if (isPrintable(bytes[i]) && bytes[i + 1] == 0x00) {
                const std::size_t start = i;
                std::string text;
                while (i + 1 < n && isPrintable(bytes[i]) && bytes[i + 1] == 0x00) {
                    text.push_back(static_cast<char>(bytes[i]));
                    i += 2;
                }
                if (text.size() >= minLen) {
                    out.push_back({baseOffset + start, StringEncoding::Utf16le,
                                   std::move(text)});
                }
            } else {
                ++i;
            }
        }
    }

    return out;
}

} // namespace mtk
