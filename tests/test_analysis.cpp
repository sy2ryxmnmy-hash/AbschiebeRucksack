/**
 * @file test_analysis.cpp
 * @brief Unit tests for the string scanner and entropy calculations.
 */
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "mtk/analysis/Entropy.hpp"
#include "mtk/analysis/StringScanner.hpp"

#include <array>
#include <cstdint>
#include <vector>

using namespace mtk;

TEST_CASE("Entropy of a constant buffer is zero", "[analysis][entropy]") {
    std::vector<std::uint8_t> zeros(1024, 0x00);
    REQUIRE_THAT(shannonEntropy(zeros),
                 Catch::Matchers::WithinAbs(0.0, 1e-9));
}

TEST_CASE("Entropy of a uniform 0..255 buffer is 8 bits", "[analysis][entropy]") {
    std::vector<std::uint8_t> uniform(256);
    for (int i = 0; i < 256; ++i) uniform[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(i);
    REQUIRE_THAT(shannonEntropy(uniform),
                 Catch::Matchers::WithinAbs(8.0, 1e-9));
}

TEST_CASE("Entropy profile tiles the input", "[analysis][entropy]") {
    std::vector<std::uint8_t> data(10000, 0x41);
    auto prof = entropyProfile(data, 4096);
    REQUIRE(prof.size() == 3);            // 4096 + 4096 + 1808
    REQUIRE(prof[0].length == 4096);
    REQUIRE(prof[2].length == 10000 - 8192);
}

TEST_CASE("Scanner finds ASCII strings above min length", "[analysis][strings]") {
    const char* raw = "\x01\x02HELLO\x00world\xff\xffhi";
    std::vector<std::uint8_t> data(raw, raw + 18);
    StringScanner scanner(StringScanOptions{/*minLength*/4, true, false, 0});
    auto found = scanner.scan(data);
    // "HELLO" and "world" qualify; "hi" (len 2) does not.
    REQUIRE(found.size() == 2);
    REQUIRE(found[0].text == "HELLO");
    REQUIRE(found[0].encoding == StringEncoding::Ascii);
    REQUIRE(found[1].text == "world");
}

TEST_CASE("Scanner decodes UTF-16LE strings", "[analysis][strings]") {
    std::vector<std::uint8_t> data;
    for (char c : std::string("Test")) { data.push_back(static_cast<std::uint8_t>(c)); data.push_back(0x00); }
    StringScanner scanner(StringScanOptions{4, false, true, 0});
    auto found = scanner.scan(data);
    REQUIRE(found.size() == 1);
    REQUIRE(found[0].text == "Test");
    REQUIRE(found[0].encoding == StringEncoding::Utf16le);
}

TEST_CASE("Scanner honours the result cap", "[analysis][strings]") {
    std::vector<std::uint8_t> data;
    for (int i = 0; i < 10; ++i) {
        for (char c : std::string("word")) data.push_back(static_cast<std::uint8_t>(c));
        data.push_back(0x00);
    }
    StringScanner scanner(StringScanOptions{4, true, false, 3});
    auto found = scanner.scan(data);
    REQUIRE(found.size() == 3);
}
