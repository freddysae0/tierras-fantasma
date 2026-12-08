cmake_minimum_required(VERSION 3.25)

project(TierrasFantasmaServer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# All executables land in build/bin, next to their config files.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Strict warnings for our own code (warnings are errors).
function(tf_strict_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX /permissive- /utf-8 /EHsc)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
  endif()
endfunction()

# ---------------------------------------------------------------------------
# tf_common: code shared by authserver and worldserver
# ---------------------------------------------------------------------------
add_library(tf_common STATIC
  src/common/app.cpp
  src/common/byte_buffer.cpp
  src/common/config.cpp
  src/common/log.cpp
  src/common/metrics.cpp
  src/common/packet.cpp
  src/common/session.cpp
  src/common/shutdown.cpp
  src/common/tick.cpp
)
target_include_directories(tf_common PUBLIC src)
target_compile_definitions(tf_common PUBLIC TF_VERSION="${PROJECT_VERSION}")
tf_strict_warnings(tf_common)

# ---------------------------------------------------------------------------
# Servers
# ---------------------------------------------------------------------------
add_executable(authserver src/authserver/main.cpp)
target_link_libraries(authserver PRIVATE tf_common)
tf_strict_warnings(authserver)

add_executable(worldserver
  src/worldserver/main.cpp
  src/worldserver/world.cpp
)
target_link_libraries(worldserver PRIVATE tf_common)
tf_strict_warnings(worldserver)

# Copy the default config next to the binaries (like the WoW emulators:
# <name>.conf.dist ships with the build; a local <name>.conf overrides it).
foreach(cfg authserver worldserver)
  add_custom_command(TARGET ${cfg} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      ${CMAKE_CURRENT_SOURCE_DIR}/config/${cfg}.conf.dist
      $<TARGET_FILE_DIR:${cfg}>/${cfg}.conf.dist)
endforeach()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
enable_testing()
add_executable(tf_tests
  tests/test_main.cpp
  tests/test_byte_buffer.cpp
  tests/test_config.cpp
  tests/test_log.cpp
  tests/test_packet.cpp
  tests/test_protocol_golden.cpp
  tests/test_session.cpp
  tests/test_tick.cpp
)
target_link_libraries(tf_tests PRIVATE tf_common)
# shared/ holds the protocol reference bytes used by both server and client.
target_compile_definitions(tf_tests PRIVATE TF_SHARED_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../shared")
tf_strict_warnings(tf_tests)
add_test(NAME unit COMMAND tf_tests)

# The generated opcodes header must match shared/protocol/opcodes.json.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME protocol_generated_up_to_date
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/../tools/protocol/gen.py --check)
endif()
