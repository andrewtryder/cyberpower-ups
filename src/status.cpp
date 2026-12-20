#include "cyberpower/ups.hpp"

#include <cmath>

namespace cyberpower {
namespace {

bool near_eq(const std::optional<double>& a, const std::optional<double>& b, double eps = 0.05) {
  if (a.has_value() != b.has_value()) return false;
  if (!a) return true;
  return std::fabs(*a - *b) <= eps;
}

bool same_opt_bool(const std::optional<bool>& a, const std::optional<bool>& b) {
  return a == b;
}

}  // namespace

bool status_changed(const Status& previous, const Status& current) {
  if (previous.ok != current.ok) return true;
  if (previous.error != current.error) return true;
  if (previous.message != current.message) return true;
  if (previous.raw != current.raw) return true;
  if (!near_eq(previous.battery_percent, current.battery_percent)) return true;
  if (!near_eq(previous.input_voltage_v, current.input_voltage_v)) return true;
  if (!near_eq(previous.output_voltage_v, current.output_voltage_v)) return true;
  if (!near_eq(previous.load_percent, current.load_percent)) return true;
  if (!near_eq(previous.runtime_seconds, current.runtime_seconds, 1.0)) return true;
  if (!near_eq(previous.frequency_hz, current.frequency_hz)) return true;
  if (!near_eq(previous.temperature_c, current.temperature_c)) return true;
  if (!near_eq(previous.battery_voltage_v, current.battery_voltage_v)) return true;
  if (!same_opt_bool(previous.ac_present, current.ac_present)) return true;
  if (!same_opt_bool(previous.charging, current.charging)) return true;
  if (!same_opt_bool(previous.discharging, current.discharging)) return true;
  if (previous.firmware_version != current.firmware_version) return true;
  if (!near_eq(previous.cycle_count, current.cycle_count)) return true;
  if (!same_opt_bool(previous.need_replacement, current.need_replacement)) return true;
  if (previous.voltage_sensitivity != current.voltage_sensitivity) return true;
  if (!near_eq(previous.shutdown_delay_s, current.shutdown_delay_s)) return true;
  if (!near_eq(previous.restore_delay_s, current.restore_delay_s)) return true;
  return false;
}

}  // namespace cyberpower