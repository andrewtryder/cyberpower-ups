#pragma once

#include "cyberpower/errors.hpp"
#include "cyberpower/protocol.hpp"

#include <iosfwd>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace cyberpower {

enum class TransportKind {
  Hid,     // IOHID, vendor 0x0764
  Serial,  // termios, default 2400 8N1
};

struct DeviceInfo {
  TransportKind transport = TransportKind::Hid;
  std::string path;          // IORegistry path or /dev/cu.* node
  std::string product;       // USB product string when the OS provides one
  std::string serial_number;
  uint16_t vendor_id = 0;
  uint16_t product_id = 0;
  int location_id = 0;
};

// Snapshot in engineering units. A field is present only when the transport
// actually returned it. Serial values come from the v2e "D" frame; HID
// values come from the USB HID Power Device usages recovered in the driver.
struct Status {
  bool ok = false;
  Error error = Error::Ok;
  std::string message;
  TransportKind transport = TransportKind::Hid;

  // Unparsed status line for serial. Empty for HID.
  std::string raw;

  std::optional<double> battery_percent;
  std::optional<double> input_voltage_v;
  std::optional<double> output_voltage_v;
  std::optional<double> load_percent;
  std::optional<double> runtime_seconds;
  std::optional<double> frequency_hz;
  std::optional<double> temperature_c;
  std::optional<double> battery_voltage_v;

  std::optional<bool> ac_present;
  std::optional<bool> charging;
  std::optional<bool> discharging;

  // --- Extended HID-only fields ---
  // Reserved for a validated device firmware string. HID 0x84/0xFE can resolve
  // to USB iProduct (the product name) on known devices, so it is deliberately
  // unavailable until a reliable distinct firmware string is recovered.
  std::optional<std::string> firmware_version;

  // Battery extras (HID Battery System page, High confidence on page/usage).
  std::optional<double> cycle_count;       // 0x85/0x8C
  std::optional<bool> need_replacement;    // 0x85/0x4B when a verified boolean indicator is present

  // Vendor 0xFF86 config values (HID only; NotSupported on serial).
  // voltage_sensitivity: 1=High, 2=Medium, 3=Low (Medium confidence on
  // value encoding — see PROTOCOL.md).
  std::optional<int> voltage_sensitivity;  // 0xFF86/0x61
  std::optional<double> shutdown_delay_s;  // 0xFF86/0x16, seconds
  std::optional<double> restore_delay_s;   // 0xFF86/0x52, seconds

  // Every tag from a serial status frame, in driver stored units.
  protocol::StatusFrame frame;
};

// True when engineering fields (or ok/error/raw) differ enough to report.
// Numeric fields use a small absolute epsilon (~0.05).
bool status_changed(const Status& previous, const Status& current);

// Options for Ups::monitor(). Runs on the calling thread (no internal worker).
struct MonitorOptions {
  std::chrono::milliseconds interval{std::chrono::seconds(2)};
  // When true, the callback runs for the first sample and whenever
  // status_changed() is true. When false, the callback runs every poll.
  bool only_on_change = true;
};

// One open UPS. Platform handles live in the .cpp files; this type does
// not mention IOKit or Win32.
class Ups {
 public:
  Ups(Ups&&) noexcept;
  Ups& operator=(Ups&&) noexcept;
  ~Ups();

  Ups(const Ups&) = delete;
  Ups& operator=(const Ups&) = delete;

  const DeviceInfo& info() const;

  // HID: read Power Device / Battery usages.
  // Serial: write "D\r" and parse the '#' frame.
  Status read_status();

  // Blocking poll loop on the calling thread. Returns when stop_flag is true.
  // Sleep is interruptible in ~50 ms slices so Ctrl-C / stop_flag reacts quickly.
  // Does not start a background thread — call from your own thread if needed.
  void monitor(MonitorOptions options,
               const std::function<void(const Status&)>& callback,
               std::atomic<bool>& stop_flag);

  // --- High-level commands ---
  // Serial: recovered CR-framed literals (B\r, T\r, …).
  // HID: Power Device usages 0x84/0x5A (alarm) and 0x84/0x58 (test), via
  // IOHIDDeviceSetValue (Feature reports on PID 0x0601: alarm id 0x0C, test 0x14).

  // Quick battery / self-test. Serial "T\r"; HID Test(1).
  Error self_test();

  // Cancel battery / self-test. Serial "CT\r"; HID Test(3).
  Error cancel_test();

  // Audible alarm helpers (HID Feature 0x84/0x5A). Serial falls back:
  // toggle_buzzer uses "B\r"; enable/disable/mute are HID-oriented and return
  // NotSupported on serial unless a text equivalent exists.
  Error enable_alarm();   // HID value 2
  Error disable_alarm();  // HID value 1
  Error mute_alarm();     // HID value 3

  // Best-effort toggle: HID mutes when enabled (2), otherwise enables (2).
  // Serial: "B\r" (v1). High for serial literal; Medium for HID policy.
  Error toggle_buzzer();

  // Rating / form factor query: "F\r" (v1, titan). High. Serial only.
  // On success, `response` holds the device reply (including trailing CR).
  Error read_rating(std::string& response);

  // Cancel pending schedule: "C\r" (v2e, titan). High. Serial only.
  Error cancel_schedule();

  // Battery calibration. Serial "TL\r" (v2e, titan). High.
  // HID: no separate TL — maps to Test(2) deep/battery test (Medium).
  Error calibrate();

  // Indicator / front-panel LED test: "TI\r" (v2e). High. Serial only.
  Error indicator_test();

  // Buzzer test: "TB\r" (v2e). High. Serial only.
  Error buzzer_test();

  // --- HID-only config writes (return NotSupported on serial) ---

  // Set voltage sensitivity (input transfer threshold preset).
  // HID: page 0xFF86 / usage 0x72 (High). Values: 1=High, 2=Medium, 3=Low
  // (Medium confidence on encoding — inferred, not confirmed by disasm).
  // Use protocol::kSensitivityHigh / kSensitivityMedium / kSensitivityLow.
  Error set_voltage_sensitivity(int level);

  // Set shutdown delay. HID: 0xFF86/0x16. Units: seconds. High.
  // Writes only if the element is writable; returns NotSupported otherwise.
  Error set_shutdown_delay(int seconds);

  // Set restore/startup delay. HID: 0xFF86/0x52. Units: seconds. High.
  Error set_restore_delay(int seconds);

  // Serial only. `command` may already end in CR; otherwise CR is appended
  // (v2e delimiter is 0x0D). HID devices return Error::NotSupported.
  // The returned string includes the trailing CR when the device sent one.
  Error transact(const std::string& command, std::string& response);

 private:
  // Helper for fire-and-forget serial commands that share a recovered literal.
  Error send_command(const char* command);
  struct Impl;
  explicit Ups(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
  friend std::vector<DeviceInfo> list_devices();
  friend std::optional<Ups> open_device(const DeviceInfo& info, std::string* error);
};

// Enumerate CyberPower HID devices (vendor 0x0764) and macOS cu.* serial
// nodes whose names match the driver's port filters.
std::vector<DeviceInfo> list_devices();

std::optional<Ups> open_device(const DeviceInfo& info, std::string* error = nullptr);

// When non-null, platform transports write capture lines (serial TX/RX,
// HID input-report hex) to this stream. Not thread-safe; for CLI capture.
// Pass nullptr to disable. Lines are independent of --json stdout.
void set_raw_dump_sink(std::ostream* out);

}  // namespace cyberpower
