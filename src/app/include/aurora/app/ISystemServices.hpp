#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace aurora::app {

class IClock {
  public:
    virtual ~IClock() = default;

    [[nodiscard]] virtual std::int64_t nowEpochMs() const noexcept = 0;
    [[nodiscard]] virtual std::int64_t steadyNowMs() const noexcept = 0;
};

class IIdGenerator {
  public:
    virtual ~IIdGenerator() = default;

    [[nodiscard]] virtual std::string nextId() = 0;
};

class IPlatformInfo {
  public:
    virtual ~IPlatformInfo() = default;

    [[nodiscard]] virtual std::string_view osName() const noexcept = 0;
    [[nodiscard]] virtual bool isMobile() const noexcept = 0;
    [[nodiscard]] virtual bool supportsSystemMediaKeys() const noexcept = 0;
    [[nodiscard]] virtual bool supportsHardwareDecode() const noexcept = 0;
};

} // namespace aurora::app
