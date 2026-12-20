#include "cyberpower/protocol.hpp"
#include "cyberpower/protocol_v3.hpp"
#include "internal/hid_linux_decode.hpp"
#include "internal/hid_mapping.hpp"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {

bool fail(const std::string& why) {
  std::cerr << "test_fixtures: " << why << "\n";
  return false;
}

std::string fixture_path(const char* name) {
  if (const char* root = std::getenv("CPUPS_FIXTURES_DIR")) {
    return std::string(root) + "/" + name;
  }
  return std::string("fixtures/") + name;
}

bool require_file(const std::string& path) {
  std::ifstream in(path);
  if (!in) return fail("missing required fixture: " + path);
  return true;
}

bool test_synthetic_status_present() {
  const std::string path = fixture_path("synthetic_status.json");
  if (!require_file(path)) return false;
  std::ifstream in(path);
  std::ostringstream buf;
  buf << in.rdbuf();
  const std::string text = buf.str();
  if (text.find("UPS_ERR_SUCCESS") == std::string::npos) return fail("synthetic error name");
  if (text.find("battery_percent") == std::string::npos) return fail("synthetic schema");
  return true;
}

bool test_serial_v2e_fixture() {
  const std::string path = fixture_path("serial/v2e/normal_status.json");
  if (!require_file(path)) return false;
  const std::string wire = "#I120.0O120.0L010B095T025.0F60.0H027.0R030C0\r";
  const auto frame = cyberpower::protocol::parse_v2e_status(wire, false);
  if (!frame.ok) return fail("v2e fixture frame parse");
  const auto it = frame.fields.find('B');
  if (it == frame.fields.end() || it->second.stored != 95000) return fail("v2e fixture B tag");
  return true;
}

bool test_report_07_golden() {
  using namespace cyberpower::platform;
  const uint8_t rep_07_real[7] = {0x07, 0x64, 0x05, 0x0A, 0x14, 0x0A, 0x64};
  Readings r;
  cyberpower::Status s;
  if (!decode_cp1500_report_07(rep_07_real, 7, r, s)) return fail("report 07 decode");
  apply_readings(r, s);
  if (s.need_replacement.has_value()) return fail("report 07 need_replacement must be absent");
  if (!s.cycle_count || std::fabs(*s.cycle_count - 10.0) > 0.05) return fail("report 07 cycle_count");
  if (!require_file(fixture_path("hid/cp1500pfclcda/report_07_online.json"))) return false;
  return true;
}

bool test_v3_zero_length_mismatch_documented() {
  const std::string encoded = cyberpower::protocol::encode_v3_chunk("", true);
  if (encoded.size() != 2) return fail("v3 zero-len encode size");
  cyberpower::protocol::V3Packet out;
  cyberpower::V3Status status = cyberpower::V3Status::Success;
  const bool decoded =
      cyberpower::protocol::decode_v3_chunk(reinterpret_cast<const uint8_t*>(encoded.data()),
                                            encoded.size(), out, status);
  if (decoded) return fail("v3 zero-len decode should reject current encoder output");
  if (status != cyberpower::V3Status::PayloadFormatFail) return fail("v3 zero-len status");
  return true;
}

}  // namespace

int main() {
  if (!test_synthetic_status_present()) return 1;
  if (!test_serial_v2e_fixture()) return 1;
  if (!test_report_07_golden()) return 1;
  if (!test_v3_zero_length_mismatch_documented()) return 1;
  std::cout << "test_fixtures: all checks passed\n";
  return 0;
}