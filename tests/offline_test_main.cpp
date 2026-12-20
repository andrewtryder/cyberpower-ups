#include "offline_suite.hpp"

#include "cyberpower/protocol.hpp"

#include <iostream>
#include <string>

int main() {
  std::string detail;
  if (!cyberpower::protocol::self_test(&detail)) {
    cpups_offline::fail("protocol::self_test: " + detail);
    return 1;
  }
  std::cout << "offline_test: protocol::self_test ok\n";

  if (!cpups_offline::test_hardcoded_frames()) return 1;
  std::cout << "offline_test: hardcoded v2e frames ok\n";

  if (!cpups_offline::test_protocol_constants()) return 1;
  std::cout << "offline_test: protocol constants ok\n";

  if (!cpups_offline::run_regression_battery()) return 1;
  std::cout << "offline_test: regression helpers ok\n";

  if (!cpups_offline::maybe_load_json_fixture(cpups_offline::fixture_path("synthetic_status.json"),
                                              true))
    return 1;
  if (!cpups_offline::maybe_load_json_fixture(
          cpups_offline::fixture_path("cp1500pfclcda_status.json"), false))
    return 1;

  std::cout << "offline_test: all checks passed\n";
  return 0;
}
