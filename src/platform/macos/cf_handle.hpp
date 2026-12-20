#pragma once

#include <CoreFoundation/CoreFoundation.h>

namespace cyberpower::platform {

template <typename T>
class CfHandle {
 public:
  CfHandle() = default;
  explicit CfHandle(T ref) noexcept : ref_(ref) {}
  ~CfHandle() { reset(); }

  CfHandle(const CfHandle&) = delete;
  CfHandle& operator=(const CfHandle&) = delete;

  CfHandle(CfHandle&& other) noexcept : ref_(other.ref_) { other.ref_ = nullptr; }
  CfHandle& operator=(CfHandle&& other) noexcept {
    if (this != &other) {
      reset();
      ref_ = other.ref_;
      other.ref_ = nullptr;
    }
    return *this;
  }

  T get() const noexcept { return ref_; }
  T release() noexcept {
    T out = ref_;
    ref_ = nullptr;
    return out;
  }

  void reset(T ref = nullptr) noexcept {
    if (ref_) CFRelease(ref_);
    ref_ = ref;
  }

 private:
  T ref_ = nullptr;
};

}  // namespace cyberpower::platform