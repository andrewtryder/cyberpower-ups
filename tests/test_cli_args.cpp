#include "cpups_args.hpp"

#include "internal/parse_integer.hpp"

#include <iostream>
#include <string>

int main() {
  {
    char* argv[] = {const_cast<char*>("cpups"), const_cast<char*>("--monitor"),
                    const_cast<char*>("--test")};
    Options options;
    if (parse_args(3, argv, options) != 2) {
      std::cerr << "test_cli_args: monitor+test not rejected\n";
      return 1;
    }
  }
  {
    char* argv[] = {const_cast<char*>("cpups"), const_cast<char*>("--test"),
                    const_cast<char*>("--buzzer")};
    Options options;
    if (parse_args(3, argv, options) != 2) {
      std::cerr << "test_cli_args: two commands not rejected\n";
      return 1;
    }
  }
  {
    char* argv[] = {const_cast<char*>("cpups"), const_cast<char*>("--self-test"),
                    const_cast<char*>("--test")};
    Options options;
    const int rc = parse_args(3, argv, options);
    if (rc != -1 || !options.self_test_only) {
      std::cerr << "test_cli_args: self-test precedence\n";
      return 1;
    }
  }
  std::cout << "test_cli_args: ok\n";
  return 0;
}