#include <cyberpower/protocol.hpp>
#include <cyberpower/ups.hpp>

#include <iostream>

int main() {
  const auto devices = cyberpower::list_devices();
  if (cyberpower::protocol::self_test(nullptr) == false) {
    std::cerr << "consumer-cmake: protocol self_test failed\n";
    return 1;
  }
  std::cout << "consumer-cmake: devices=" << devices.size() << " self_test=ok\n";
  return 0;
}