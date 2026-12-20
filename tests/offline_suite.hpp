#pragma once

#include <string>

namespace cpups_offline {

bool fail(const std::string& why);

bool test_hardcoded_frames();
bool test_malformed_numbers();
bool test_protocol_constants();
bool test_pure_helpers();
bool test_toggle_buzzer();
bool test_hid_mapping();
bool test_safe_serial_discovery();
bool test_hid_feature_validation_and_decoding();
bool test_battery_replacement_handling();
bool test_unsupported_device_profile_and_controls();
bool test_expanded_hid_fixtures();
bool test_serial_protocol_negative_paths();
#ifndef _WIN32
bool test_nonblocking_write_timeout();
bool test_posix_termios_configuration();
#endif

bool maybe_load_json_fixture(const std::string& path, bool required);
std::string fixture_path(const char* name);

bool run_regression_battery();
bool run_protocol_text_domain();
bool run_hid_domain();
bool run_serial_domain();
bool run_device_domain();

}  // namespace cpups_offline