#pragma once

#include <mpv/client.h>

namespace aurora::playback::mpv {

/// Move-only RAII wrapper for mpv_handle*.
/// Always terminates and destroys the handle via mpv_terminate_destroy().
class MpvHandle final {
  public:
    MpvHandle() noexcept = default;
    explicit MpvHandle(mpv_handle* handle) noexcept : handle_(handle) {}

    ~MpvHandle() {
        reset();
    }

    MpvHandle(const MpvHandle&) = delete;
    MpvHandle& operator=(const MpvHandle&) = delete;

    MpvHandle(MpvHandle&& other) noexcept : handle_(other.release()) {}

    MpvHandle& operator=(MpvHandle&& other) noexcept {
        if (this != &other) {
            reset();
            handle_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] mpv_handle* get() const noexcept {
        return handle_;
    }
    [[nodiscard]] explicit operator bool() const noexcept {
        return handle_ != nullptr;
    }

    mpv_handle* release() noexcept {
        mpv_handle* tmp = handle_;
        handle_ = nullptr;
        return tmp;
    }

    void reset(mpv_handle* next = nullptr) noexcept {
        if (handle_ != nullptr) {
            mpv_terminate_destroy(handle_);
        }
        handle_ = next;
    }

  private:
    mpv_handle* handle_{nullptr};
};

} // namespace aurora::playback::mpv
