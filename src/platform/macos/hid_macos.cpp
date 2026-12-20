#include "internal/transport.hpp"

#include "hid_macos_internal.hpp"

#include "cyberpower/protocol.hpp"
#include "internal/hid_mapping.hpp"

#include <IOKit/hid/IOHIDManager.h>

#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <string>

namespace cyberpower::platform {
namespace {

class HidTransport : public Transport {
 public:
  HidTransport(IOHIDManagerRef manager, IOHIDDeviceRef device, DeviceInfo info)
      : manager_(manager), device_(device), info_(std::move(info)) {
    CFRetain(manager_);
    CFRetain(device_);
    alarm_element_ = find_control_element(device_, protocol::kPagePowerDevice,
                                          protocol::kUsageAudibleAlarmControl);
    test_element_ = find_control_element(device_, protocol::kPagePowerDevice, protocol::kUsageTest);
    IOHIDDeviceRegisterInputReportCallback(device_, report_, sizeof report_, &HidTransport::on_report,
                                           this);
    IOHIDDeviceScheduleWithRunLoop(device_, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
  }

  ~HidTransport() override {
    IOHIDDeviceUnscheduleFromRunLoop(device_, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    IOHIDDeviceRegisterInputReportCallback(device_, report_, sizeof report_, nullptr, nullptr);
    IOHIDDeviceClose(device_, kIOHIDOptionsTypeNone);
    if (alarm_element_ != nullptr) CFRelease(alarm_element_);
    if (test_element_ != nullptr) CFRelease(test_element_);
    CFRelease(device_);
    IOHIDManagerUnscheduleFromRunLoop(manager_, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    IOHIDManagerClose(manager_, kIOHIDOptionsTypeNone);
    CFRelease(manager_);
  }

  const DeviceInfo& info() const override { return info_; }

  Status read_status() override {
    Status status;
    status.transport = TransportKind::Hid;
    status.ok = true;

    CFArrayRef elements = IOHIDDeviceCopyMatchingElements(device_, nullptr, kIOHIDOptionsTypeNone);
    if (elements == nullptr) {
      status.ok = false;
      status.error = Error::Io;
      status.message = "IOHIDDeviceCopyMatchingElements failed";
      return status;
    }

    Readings readings;
    const CFIndex count = CFArrayGetCount(elements);
    for (CFIndex i = 0; i < count; ++i) {
      auto* element = static_cast<IOHIDElementRef>(
          const_cast<void*>(CFArrayGetValueAtIndex(elements, i)));
      double value = 0;
      if (!read_physical(device_, element, value)) continue;

      const HidElement desc = to_hid_element(element);
      const char* mapped_to = map_element(desc, value, readings, status);
      if (raw_dump_sink() != nullptr && mapped_to != nullptr) {
        char line[128];
        std::snprintf(line, sizeof line, "elem [%s] id=%u pg=%04x ug=%04x val=%g -> %s",
                      element_type_label(desc.type), desc.report_id, desc.page, desc.usage, value,
                      mapped_to);
        dump_raw_line(line);
      }
    }
    CFRelease(elements);

    apply_readings(readings, status);

    if (!readings.remain && !readings.load && !readings.input_v && !readings.runtime) {
      status.ok = false;
      status.error = Error::RespNoAvailableItem;
      status.message = "HID device exposed none of the recovered status usages";
    }

    if (raw_dump_sink() != nullptr) dump_read_diagnostics(readings, status);
    return status;
  }

  Error transact(const std::string&, std::string&) override { return Error::NotSupported; }

  Error set_alarm_control(int value) override {
    return macos_write_control(device_, alarm_element_, protocol::kUsageAudibleAlarmControl, value,
                               fallback_alarm_report_id());
  }

  Error get_alarm_control(int& value) override {
    if (alarm_element_ == nullptr) return Error::NotSupported;
    IOHIDValueRef hid_value = nullptr;
    if (IOHIDDeviceGetValue(device_, alarm_element_, &hid_value) != kIOReturnSuccess ||
        hid_value == nullptr) {
      return Error::Io;
    }
    value = static_cast<int>(IOHIDValueGetIntegerValue(hid_value));
    return Error::Ok;
  }

  Error set_test_mode(int value) override {
    return macos_write_control(device_, test_element_, protocol::kUsageTest, value,
                               fallback_test_report_id());
  }

  Error set_voltage_sensitivity(int level) override {
    return macos_write_vendor_control(device_, protocol::kUsageVendorSensitivityWrite, level);
  }

  Error set_shutdown_delay(int seconds) override {
    return macos_write_vendor_control(device_, protocol::kUsageVendorShutdownDelay, seconds);
  }

  Error set_restore_delay(int seconds) override {
    return macos_write_vendor_control(device_, protocol::kUsageVendorRestoreDelay, seconds);
  }

 private:

  void dump_read_diagnostics(const Readings& readings, Status& status) {
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
    if (last_report_len_ > 0) {
      status.raw = hex_bytes(last_report_, last_report_len_);
      dump_raw_line("hid report " + status.raw);
    } else {
      dump_raw_line("hid read_status (no input report cached)");
    }
    dump_raw_line(summarize(readings, status));
  }

  std::optional<uint8_t> fallback_alarm_report_id() const {
    if (info_.product_id == protocol::kPidCp1500Pfclcda) return protocol::kPid0601AlarmReportId;
    return std::nullopt;
  }

  std::optional<uint8_t> fallback_test_report_id() const {
    if (info_.product_id == protocol::kPidCp1500Pfclcda) return protocol::kPid0601TestReportId;
    return std::nullopt;
  }

  static std::string hex_bytes(const uint8_t* data, CFIndex len) {
    std::string out;
    out.reserve(static_cast<std::size_t>(len) * 3);
    for (CFIndex i = 0; i < len; ++i) {
      if (i != 0) out.push_back(' ');
      char buf[8];
      std::snprintf(buf, sizeof buf, "%02x", data[i]);
      out += buf;
    }
    return out;
  }

  static void on_report(void* context, IOReturn, void*, IOHIDReportType type, uint32_t report_id,
                        uint8_t* report, CFIndex len) {
    auto* self = static_cast<HidTransport*>(context);
    if (self == nullptr || report == nullptr || len <= 0) return;
    const CFIndex copy_len = len < static_cast<CFIndex>(sizeof self->last_report_)
                                 ? len
                                 : static_cast<CFIndex>(sizeof self->last_report_);
    std::memcpy(self->last_report_, report, static_cast<std::size_t>(copy_len));
    self->last_report_len_ = copy_len;
    if (raw_dump_sink() == nullptr) return;
    try {
      char header[64];
      std::snprintf(header, sizeof header, "hid report type=%u id=%u len=%ld ",
                    static_cast<unsigned>(type), report_id, static_cast<long>(len));
      dump_raw_line(std::string(header) + hex_bytes(report, len));
    } catch (...) {
    }
  }

  IOHIDManagerRef manager_;
  IOHIDDeviceRef device_;
  DeviceInfo info_;
  IOHIDElementRef alarm_element_ = nullptr;
  IOHIDElementRef test_element_ = nullptr;
  uint8_t report_[1024] = {};
  uint8_t last_report_[1024] = {};
  CFIndex last_report_len_ = 0;
};

}  // namespace

std::unique_ptr<Transport> open_hid(const DeviceInfo& info, std::string& error) {
  IOHIDManagerRef manager = make_manager(error);
  if (manager == nullptr) return nullptr;
  IOHIDDeviceRef chosen = nullptr;
  for (IOHIDDeviceRef device : matched_devices(manager)) {
    if (info_from(device).path == info.path) {
      chosen = device;
      CFRetain(chosen);
      break;
    }
  }
  if (chosen == nullptr) {
    destroy_manager(manager);
    error = "HID device is no longer present";
    return nullptr;
  }
  IOReturn opened = IOHIDDeviceOpen(chosen, kIOHIDOptionsTypeSeizeDevice);
  if (opened != kIOReturnSuccess) opened = IOHIDDeviceOpen(chosen, kIOHIDOptionsTypeNone);
  if (opened != kIOReturnSuccess) {
    CFRelease(chosen);
    destroy_manager(manager);
    error = "IOHIDDeviceOpen failed";
    return nullptr;
  }
  std::unique_ptr<Transport> transport(new HidTransport(manager, chosen, info_from(chosen)));
  CFRelease(chosen);
  CFRelease(manager);
  return transport;
}

}  // namespace cyberpower::platform