#pragma once

#include "internal/c_api_internal.hpp"

#include "cyberpower/errors.hpp"

#include <type_traits>

namespace cyberpower::capi {

constexpr int error_as_int(Error code) {
  return static_cast<int>(code);
}
constexpr int kIoError = error_as_int(Error::Io);

template <typename Fn>
auto run_c_api(Fn&& fn) noexcept -> decltype(fn()) {
  using Result = decltype(fn());
  try {
    return fn();
  } catch (...) {
    if constexpr (std::is_same_v<Result, void>) {
      return;
    } else if constexpr (std::is_same_v<Result, int>) {
      return kIoError;
    } else if constexpr (std::is_same_v<Result, cp_device_list>) {
      return cp_device_list{};
    } else if constexpr (std::is_same_v<Result, cp_ups*>) {
      return nullptr;
    } else if constexpr (std::is_same_v<Result, cp_ups_stop_token*>) {
      return nullptr;
    } else {
      return Result{};
    }
  }
}

template <typename Op>
int run_op(cp_ups* ups, Op op) noexcept {
  if (ups == nullptr) return kIoError;
  try {
    return error_as_int(op(as_session(ups)->ups));
  } catch (...) {
    return kIoError;
  }
}

}  // namespace cyberpower::capi