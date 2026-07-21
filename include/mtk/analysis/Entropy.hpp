/**
 * @file Entropy.hpp
 * @brief Shannon-entropy estimation over memory regions.
 *
 * Entropy measures per-byte information density on a 0..8 bits scale. Forensic
 * relevance:
 *   - ~0.0        : long runs of a single value (zeroed / uninitialised pages)
 *   - ~4.5-6.0    : typical code and structured data
 *   - > 7.0       : compressed or encrypted data, packed executables
 * Highlighting high-entropy regions quickly locates packed malware or encrypted
 * blobs inside an otherwise mundane dump.
 *
 * @copyright MIT
 */
#ifndef MTK_ANALYSIS_ENTROPY_HPP
#define MTK_ANALYSIS_ENTROPY_HPP

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace mtk {

/**
 * @brief Shannon entropy (in bits/byte, range 0..8) of a byte range.
 * @param bytes The region to measure.
 * @return 0.0 for an empty range; otherwise the entropy.
 */
[[nodiscard]] double shannonEntropy(std::span<const std::uint8_t> bytes) noexcept;

/// @brief One entropy sample covering a fixed-size window of the dump.
struct EntropyWindow {
    std::uint64_t offset;  ///< Start offset of the window in the dump.
    std::size_t   length;  ///< Window size in bytes (last window may be shorter).
    double        entropy; ///< Shannon entropy of the window (0..8).
};

/**
 * @brief Compute an entropy profile by tiling the input into equal windows.
 * @param bytes      Region to profile.
 * @param windowSize Bytes per window (e.g. 4096). Must be > 0.
 * @param baseOffset File offset of bytes[0] so window offsets are absolute.
 * @return One EntropyWindow per tile, in order. Empty if windowSize == 0.
 *
 * This drives the GUI's entropy heat-strip: each window becomes one coloured
 * cell, so analysts can spot high-entropy bands at a glance.
 */
[[nodiscard]] std::vector<EntropyWindow>
entropyProfile(std::span<const std::uint8_t> bytes, std::size_t windowSize,
               std::uint64_t baseOffset = 0);

} // namespace mtk

#endif // MTK_ANALYSIS_ENTROPY_HPP
