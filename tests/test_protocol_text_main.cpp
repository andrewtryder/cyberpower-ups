#include "offline_suite.hpp"

#include <iostream>

int main() {
  if (!cpups_offline::run_protocol_text_domain()) return 1;
  std::cout << "test_protocol_text: ok\n";
  return 0;
}