#include "cyberpower/ups.hpp"

#include "internal/transport.hpp"
#include "internal/device_helpers.hpp"

#include <memory>
#include <optional>
#include <vector>

namespace cyberpower {

struct Ups::Impl {
  std::unique_ptr<platform::Transport> transport;
};

Ups::Ups(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

Ups::Ups(Ups&&) noexcept = default;
Ups& Ups::operator=(Ups&&) noexcept = default;
Ups::~Ups() = default;

const DeviceInfo& Ups::info() const { return impl_->transport->info(); }

Status Ups::read_status() { return impl_->transport->read_status(); }

Error Ups::send_command(const char* command) {
  std::string unused;
  return impl_->transport->transact(command, unused);
}

Error Ups::self_test() {
  const Error hid = impl_->transport->set_test_mode(protocol::kTestQuick);
  if (hid != Error::NotSupported) return hid;
  return send_command(protocol::cmd::kBatteryTestQuick);
}

Error Ups::cancel_test() {
  const Error hid = impl_->transport->set_test_mode(protocol::kTestAbort);
  if (hid != Error::NotSupported) return hid;
  return send_command(protocol::cmd::kCancelOrSelfTest);
}

Error Ups::enable_alarm() {
  return impl_->transport->set_alarm_control(protocol::kAlarmEnable);
}

Error Ups::disable_alarm() {
  return impl_->transport->set_alarm_control(protocol::kAlarmDisable);
}

Error Ups::mute_alarm() {
  return impl_->transport->set_alarm_control(protocol::kAlarmMute);
}

Error internal::toggle_buzzer(platform::Transport& transport) {
  int current = 0;
  const Error read = transport.get_alarm_control(current);
  if (read == Error::Ok) {
    const int next =
        (current == protocol::kAlarmEnable) ? protocol::kAlarmMute : protocol::kAlarmEnable;
    return transport.set_alarm_control(next);
  }
  if (read != Error::NotSupported) return read;
  std::string unused;
  return transport.transact(protocol::cmd::kToggleBuzzer, unused);
}

Error Ups::toggle_buzzer() {
  return internal::toggle_buzzer(*impl_->transport);
}

Error Ups::read_rating(std::string& response) {
  return impl_->transport->transact(protocol::cmd::kRating, response);
}

Error Ups::cancel_schedule() { return send_command(protocol::cmd::kCancelSchedule); }

Error Ups::calibrate() {
  const Error hid = impl_->transport->set_test_mode(protocol::kTestDeep);
  if (hid != Error::NotSupported) return hid;
  return send_command(protocol::cmd::kBatteryCalibrate);
}

Error Ups::indicator_test() { return send_command(protocol::cmd::kIndicatorTest); }

Error Ups::buzzer_test() { return send_command(protocol::cmd::kBuzzerTest); }

Error Ups::set_voltage_sensitivity(int level) {
  if (level != protocol::kSensitivityHigh && level != protocol::kSensitivityMedium &&
      level != protocol::kSensitivityLow) return Error::ReqParamOutOfRange;
  return impl_->transport->set_voltage_sensitivity(level);
}

Error Ups::set_shutdown_delay(int seconds) {
  if (seconds < 0) return Error::ReqParamOutOfRange;
  return impl_->transport->set_shutdown_delay(seconds);
}

Error Ups::set_restore_delay(int seconds) {
  if (seconds < 0) return Error::ReqParamOutOfRange;
  return impl_->transport->set_restore_delay(seconds);
}

Error Ups::transact(const std::string& command, std::string& response) {
  return impl_->transport->transact(command, response);
}

std::optional<Ups> open_device(const DeviceInfo& info, std::string* error) {
  std::string local;
  std::unique_ptr<platform::Transport> transport;
  if (info.transport == TransportKind::Hid) {
    transport = platform::open_hid(info, local);
  } else {
    transport = platform::open_serial(info, local);
  }
  if (!transport) {
    if (error) *error = local;
    return std::nullopt;
  }
  auto impl = std::make_unique<Ups::Impl>();
  impl->transport = std::move(transport);
  return Ups(std::move(impl));
}

std::vector<DeviceInfo> list_devices() {
  std::vector<DeviceInfo> all = platform::list_hid();
  std::vector<DeviceInfo> serial = platform::list_serial();
  all.insert(all.end(), serial.begin(), serial.end());
  return all;
}

}  // namespace cyberpower