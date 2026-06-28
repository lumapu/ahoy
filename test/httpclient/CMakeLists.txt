cmake_minimum_required(VERSION 3.16)
project(HttpClientTests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- CTest ------------------------------------------------------------------
include(CTest)

# ---- GoogleTest -------------------------------------------------------------
find_package(GTest QUIET)
if(NOT GTest_FOUND)
    message(FATAL_ERROR "GoogleTest not found. Install libgtest-dev or build from /usr/src/googletest.")
endif()

# ---- Include paths ----------------------------------------------------------
# Library root (resolves "http/...", "platform/...", etc.)
set(LIB_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

include_directories(
    ${LIB_ROOT}
    ${CMAKE_CURRENT_SOURCE_DIR}/stubs   # Arduino.h, Stream.h, AsyncTCP.h stubs
)

# ---- Unit tests (pure logic, no mocks) --------------------------------------
add_executable(unit_tests
    unit/test_HttpHeaderParser.cpp
    unit/test_HttpChunkedDecoder.cpp
    unit/test_HttpUrlParser.cpp
    unit/test_HttpRequestBuilder.cpp
    unit/test_SlotGuard.cpp
)
target_link_libraries(unit_tests PRIVATE GTest::gtest_main mbedcrypto)

# Use add_test instead of gtest_discover_tests: discovery mode runs the binary
# during cmake --build which fails in some Docker environments.
add_test(NAME unit_tests COMMAND unit_tests)
