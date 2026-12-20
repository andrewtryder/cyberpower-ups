#include "offline_suite.hpp"

#include <iostream>

int main() {
  if (!cpups_offline::run_hid_domain()) return 1;
  std::cout << "test_hid_offline: ok\n";
  return 0;
}