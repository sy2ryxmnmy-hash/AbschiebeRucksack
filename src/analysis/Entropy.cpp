/**
 * @file Entropy.cpp
 * @brief Implementation of Shannon-entropy helpers.
 */
#include "mtk/analysis/Entropy.hpp"

#include <array>
#include <cmath>

namespace mtk {

double shannonEntropy(std::span<const std::uint8_t> bytes) noexcept {
    if (bytes.empty()) return 0.0;

    // Histogram of byte values. std::array keeps it on the stack, zero-alloc.
    std::array<std::size_t, 256> freq{};
    for (std::uint8_t b : bytes) {
        ++freq[b];
    }

    // H = -sum(p_i * log2(p_i)) over observed symbols.
    const double total = static_cast<double>(bytes.size());
    double entropy = 0.0;
    for (std::size_t count : freq) {
        if (count == 0) continue;
        const double p = static_cast<double>(count) / total;
        entropy -= p * std::log2(p);
    }
    return entropy;
}

std::vector<EntropyWindow>
entropyProfile(std::span<const std::uint8_t> bytes, std::size_t windowSize,
               std::uint64_t baseOffset) {
    std::vector<EntropyWindow> out;
    if (windowSize == 0 || bytes.empty()) return out;

    out.reserve(bytes.size() / windowSize + 1);
    for (std::size_t off = 0; off < bytes.size(); off += windowSize) {
        const std::size_t len = std::min(windowSize, bytes.size() - off);
        const auto window = bytes.subspan(off, len);
        out.push_back({baseOffset + off, len, shannonEntropy(window)});
    }
    return out;
}

} // namespace mtk
