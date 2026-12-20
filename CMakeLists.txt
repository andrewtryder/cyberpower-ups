cmake_minimum_required(VERSION 3.16)
project(cyberpower-ups
  VERSION 0.9.0 # x-release-please-version
  DESCRIPTION "C++17 library and CLI for CyberPower UPS devices over USB HID and serial"
  LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(CYBERPOWER_ENABLE_WARNINGS "Enable useful project compiler warnings" OFF)
option(CYBERPOWER_ENABLE_SANITIZERS "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

function(cpups_enable_warnings target)
  if(NOT CYBERPOWER_ENABLE_WARNINGS)
    return()
  endif()
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endfunction()

if(CYBERPOWER_ENABLE_WARNINGS)
  if(MSVC)
    add_compile_options(/W4 /permissive-)
  else()
    add_compile_options(-Wall -Wextra -Wpedantic)
  endif()
endif()

if(CYBERPOWER_ENABLE_SANITIZERS)
  if(NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
  endif()
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
find_package(Threads REQUIRED)

add_library(cyberpower-ups
  src/errors.cpp
  src/protocol.cpp
  src/protocol_text.cpp
  src/protocol_v3.cpp
  src/device.cpp
  src/device_monitor.cpp
  src/status.cpp
  src/c_api.cpp
  src/c_api_status.cpp
  src/c_api_monitor.cpp
  src/raw_dump.cpp
  src/serial_discovery.cpp
  src/serial_write.cpp
  src/parse_integer.cpp
  src/hid_mapping.cpp
)

add_library(cyberpower-ups::cyberpower-ups ALIAS cyberpower-ups)
cpups_enable_warnings(cyberpower-ups)

target_include_directories(cyberpower-ups
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_features(cyberpower-ups PUBLIC cxx_std_17)
target_link_libraries(cyberpower-ups PRIVATE Threads::Threads)

set_target_properties(cyberpower-ups PROPERTIES
  VERSION ${PROJECT_VERSION}
  SOVERSION 0
  EXPORT_NAME cyberpower-ups
  OUTPUT_NAME cyberpower-ups
)

if(UNIX)
  target_sources(cyberpower-ups PRIVATE
    src/serial_posix.cpp
    src/serial_transport_posix.cpp
  )
endif()

if(APPLE)
  target_sources(cyberpower-ups PRIVATE
    src/platform/macos/hid_macos.cpp
    src/platform/macos/hid_macos_controls.cpp
    src/platform/macos/hid_macos_discovery.cpp
    src/platform/macos/hid_macos_elements.cpp
    src/platform/macos/serial_macos.cpp
  )
  target_include_directories(cyberpower-ups PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/macos
  )
  target_link_libraries(cyberpower-ups PUBLIC
    "-framework IOKit"
    "-framework CoreFoundation"
  )
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_sources(cyberpower-ups PRIVATE
    src/hid_linux_decode.cpp
    src/platform/linux/hid_linux.cpp
    src/platform/linux/serial_linux.cpp
  )
elseif(WIN32)
  target_sources(cyberpower-ups PRIVATE src/platform/windows/transport_stub.cpp)
else()
  target_sources(cyberpower-ups PRIVATE src/platform/windows/transport_stub.cpp)
endif()

if(APPLE)
  set(PC_PLATFORM_LIBS "-framework IOKit -framework CoreFoundation")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(PC_PLATFORM_LIBS "-lstdc++")
else()
  set(PC_PLATFORM_LIBS "")
endif()

add_executable(cpups tools/cpups.cpp tools/cpups_args.cpp tools/cpups_format.cpp)
target_link_libraries(cpups PRIVATE cyberpower-ups)
target_include_directories(cpups PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(list_and_status examples/list_and_status.cpp)
target_link_libraries(list_and_status PRIVATE cyberpower-ups)

# ---------------------------------------------------------------------------
# Offline tests (no UPS required)
# ---------------------------------------------------------------------------

include(CTest)
if(BUILD_TESTING)
  set(CPUPS_OFFLINE_SUITE_SRC tests/offline_suite.cpp)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(CPUPS_OFFLINE_DECODE_SRC src/hid_linux_decode.cpp)
  else()
    set(CPUPS_OFFLINE_DECODE_SRC "")
  endif()

  function(cpups_add_offline_suite_target target)
    add_executable(${target} ${ARGN} ${CPUPS_OFFLINE_SUITE_SRC} ${CPUPS_OFFLINE_DECODE_SRC})
    target_link_libraries(${target} PRIVATE cyberpower-ups)
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  endfunction()

  cpups_add_offline_suite_target(offline_test tests/offline_test_main.cpp)
  add_test(NAME offline_test COMMAND offline_test)
  set_tests_properties(offline_test PROPERTIES
    ENVIRONMENT "CPUPS_FIXTURES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
  )

  cpups_add_offline_suite_target(test_protocol_text tests/test_protocol_text_main.cpp)
  add_test(NAME test_protocol_text COMMAND test_protocol_text)
  cpups_add_offline_suite_target(test_hid_offline tests/test_hid_offline_main.cpp)
  add_test(NAME test_hid_offline COMMAND test_hid_offline)

  add_executable(test_hid_identity tests/test_hid_identity.cpp)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(test_hid_identity PRIVATE src/hid_linux_decode.cpp)
  endif()
  target_link_libraries(test_hid_identity PRIVATE cyberpower-ups)
  target_include_directories(test_hid_identity PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  add_test(NAME test_hid_identity COMMAND test_hid_identity)

  add_executable(test_cli_args tests/test_cli_args.cpp tools/cpups_args.cpp)
  target_link_libraries(test_cli_args PRIVATE cyberpower-ups)
  target_include_directories(test_cli_args PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/tools
  )
  add_test(NAME test_cli_args COMMAND test_cli_args)

  add_executable(test_cli_format tests/test_cli_format.cpp tools/cpups_format.cpp)
  target_link_libraries(test_cli_format PRIVATE cyberpower-ups)
  target_include_directories(test_cli_format PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/tools
  )
  add_test(NAME test_cli_format COMMAND test_cli_format)

  add_executable(test_c_api tests/test_c_api.cpp)
  target_link_libraries(test_c_api PRIVATE cyberpower-ups)
  target_include_directories(test_c_api PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  add_test(NAME test_c_api COMMAND test_c_api)

  add_executable(test_fixtures tests/test_fixtures.cpp)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(test_fixtures PRIVATE src/hid_linux_decode.cpp)
  endif()
  target_link_libraries(test_fixtures PRIVATE cyberpower-ups)
  target_include_directories(test_fixtures PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  add_test(NAME test_fixtures COMMAND test_fixtures)
  set_tests_properties(test_fixtures PROPERTIES
    ENVIRONMENT "CPUPS_FIXTURES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
  )

  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    add_test(NAME version_sync COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/check-version-sync.py)
    add_test(NAME fixture_schema COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_fixture_schema.py)
    set_tests_properties(fixture_schema PROPERTIES
      ENVIRONMENT "CPUPS_FIXTURES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    )
    find_program(PKG_CONFIG_EXECUTABLE NAMES pkg-config pkgconf)
    if(PKG_CONFIG_EXECUTABLE)
      execute_process(
        COMMAND "${PKG_CONFIG_EXECUTABLE}" --version
        RESULT_VARIABLE PKG_CONFIG_RESULT
        OUTPUT_QUIET
        ERROR_QUIET
      )
      if("${PKG_CONFIG_RESULT}" STREQUAL "0")
        add_test(NAME pkgconfig_reloc
          COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_pkgconfig_reloc.py
            "${PKG_CONFIG_EXECUTABLE}"
        )
      endif()
    endif()
  endif()
endif()

# ---------------------------------------------------------------------------
# Install / package config
# ---------------------------------------------------------------------------

install(TARGETS cyberpower-ups
  EXPORT cyberpower-upsTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(TARGETS cpups
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(DIRECTORY include/cyberpower
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h"
)

install(EXPORT cyberpower-upsTargets
  FILE cyberpower-upsTargets.cmake
  NAMESPACE cyberpower-ups::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cyberpower-ups
)

configure_package_config_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/cmake/cyberpower-upsConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/cyberpower-upsConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cyberpower-ups
)

write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/cyberpower-upsConfigVersion.cmake
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion
)

install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/cyberpower-upsConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/cyberpower-upsConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cyberpower-ups
)

configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/cmake/cyberpower-ups.pc.in
  ${CMAKE_CURRENT_BINARY_DIR}/cyberpower-ups.pc
  @ONLY
)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/cyberpower-ups.pc
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/udev/99-cyberpower-ups.rules
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/udev/rules.d
  )
endif()
