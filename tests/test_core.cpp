/**
 * @file test_core.cpp
 * @brief Unit tests for the core foundation (Error/Result/Status, Logger).
 */
#include <catch2/catch_test_macros.hpp>

#include "mtk/core/Error.hpp"
#include "mtk/core/Logger.hpp"

#include <memory>
#include <vector>

using namespace mtk;

TEST_CASE("Result carries a value on success", "[core][result]") {
    Result<int> r = 42;
    REQUIRE(r.hasValue());
    REQUIRE(static_cast<bool>(r));
    REQUIRE(*r == 42);
    REQUIRE(r.valueOr(-1) == 42);
}

TEST_CASE("Result carries an error on failure", "[core][result]") {
    Result<int> r = makeError<int>(ErrorCode::OutOfRange, "offset past end");
    REQUIRE_FALSE(r.hasValue());
    REQUIRE_FALSE(static_cast<bool>(r));
    REQUIRE(r.error().code() == ErrorCode::OutOfRange);
    REQUIRE(r.valueOr(-1) == -1);
    REQUIRE(r.error().describe() == "OutOfRange: offset past end");
}

TEST_CASE("Status distinguishes success from failure", "[core][status]") {
    Status ok = Status::success();
    REQUIRE(ok.ok());

    Status bad = Error{ErrorCode::ParseError, "bad magic"};
    REQUIRE_FALSE(bad.ok());
    REQUIRE(bad.error().code() == ErrorCode::ParseError);
}

TEST_CASE("ErrorCode stringification is stable", "[core][error]") {
    REQUIRE(toString(ErrorCode::IoError) == "IoError");
    REQUIRE(toString(ErrorCode::PermissionDenied) == "PermissionDenied");
}

namespace {
/// @brief Test sink that records every level it receives.
class CountingSink final : public ILogSink {
public:
    void write(const LogRecord& r) override { levels.push_back(r.level); }
    std::vector<LogLevel> levels;
};
} // namespace

TEST_CASE("Logger filters messages below the active level", "[core][logger]") {
    Logger logger;
    auto sink = std::make_shared<CountingSink>();
    logger.addSink(sink);

    logger.setLevel(LogLevel::Warning);
    logger.debug("dropped");
    logger.info("dropped");
    logger.warning("kept");
    logger.error("kept");

    REQUIRE(sink->levels.size() == 2);
    REQUIRE(sink->levels[0] == LogLevel::Warning);
    REQUIRE(sink->levels[1] == LogLevel::Error);
}

TEST_CASE("Logger fans out to multiple sinks", "[core][logger]") {
    Logger logger;
    auto a = std::make_shared<CountingSink>();
    auto b = std::make_shared<CountingSink>();
    logger.addSink(a);
    logger.addSink(b);
    logger.setLevel(LogLevel::Debug);

    logger.info("hello");

    REQUIRE(a->levels.size() == 1);
    REQUIRE(b->levels.size() == 1);
}
