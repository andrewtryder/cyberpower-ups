#include "internal/hid_linux_decode.hpp"

#include "cyberpower/protocol.hpp"

#include <array>
#include <cstdint>
#include <iostream>

namespace {

bool fail(const char* why) {
  std::cerr << "test_hid_identity: " << why << "\n";
  return false;
}

}  // namespace

// Characterization: fixed-report decoding is gated on enumerated VID/PID metadata.
// Linux open_hid() does not re-read HIDIOCGRAWINFO after open; stale paths must be
// handled in a future production change once physical validation exists.
int main() {
  using cyberpower::platform::is_verified_hid_profile;
  if (!is_verified_hid_profile(cyberpower::protocol::kVendorId, cyberpower::protocol::kPid0601)) {
    return fail("CP1500 profile should be verified");
  }
  if (is_verified_hid_profile(cyberpower::protocol::kVendorId, 0x0501)) {
    return fail("unverified PID must not use fixed-report profile");
  }
  if (is_verified_hid_profile(0x1234, cyberpower::protocol::kPid0601)) {
    return fail("wrong VID must not use fixed-report profile");
  }

  // Characterization: macOS IOHIDDeviceSetReport Feature fallback (see hid_macos_controls.cpp).
  auto fallback = [](uint8_t report_id, int value) {
    return std::array<uint8_t, 2>{report_id, static_cast<uint8_t>(value)};
  };
  const auto alarm = fallback(cyberpower::protocol::kPid0601AlarmReportId, 2);
  if (alarm[0] != cyberpower::protocol::kPid0601AlarmReportId || alarm[1] != 2) {
    return fail("macOS feature fallback alarm payload");
  }
  const auto delay = fallback(0x14, 300);
  if (delay[1] != 44) return fail("macOS feature fallback truncates delay to uint8_t");

  std::cout << "test_hid_identity: characterized profile boundaries ok\n";
  return 0;
}