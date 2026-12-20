#include "cpups_format.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>

int main() {
  if (json_escape("a\"b\\c\r\n") != "a\\\"b\\\\c\\r\\n") {
    std::cerr << "test_cli_format: json_escape\n";
    return 1;
  }
  cyberpower::Status status;
  status.ok = true;
  status.error = cyberpower::Error::Ok;
  status.battery_percent = 95.0;
  std::ostringstream out;
  print_status_json_object(out, status);
  const std::string json = out.str();
  if (json.find("\"battery_percent\":95") == std::string::npos) {
    std::cerr << "test_cli_format: battery field\n";
    return 1;
  }
  status.battery_percent = std::numeric_limits<double>::quiet_NaN();
  std::ostringstream out2;
  print_status_json_object(out2, status);
  if (out2.str().find("null") == std::string::npos) {
    std::cerr << "test_cli_format: nan as null\n";
    return 1;
  }
  std::cout << "test_cli_format: ok\n";
  return 0;
}