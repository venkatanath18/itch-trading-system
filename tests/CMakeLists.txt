include(FetchContent)
# newer versions need C++17
FetchContent_Declare(googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.tar.gz
  URL_HASH SHA256=8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7
  DOWNLOAD_EXTRACT_TIMESTAMP ON)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(unit_tests
  test_smoke.cpp
  test_parser.cpp
  test_book.cpp
  test_book_random.cpp
  test_fast_book.cpp
  test_signals.cpp
  test_strategy_formulas.cpp
  test_risk.cpp
  test_exchange.cpp
  test_system.cpp
  test_spsc.cpp
)
target_link_libraries(unit_tests PRIVATE core GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(unit_tests DISCOVERY_TIMEOUT 60)

# libFuzzer if BUILD_FUZZER is on (clang on Linux), otherwise the small fuzzer in
# standalone_main.cpp, which also runs as a test
add_executable(make_seeds fuzz/make_seeds.cpp)
target_link_libraries(make_seeds PRIVATE core)

if(BUILD_FUZZER)
  add_executable(fuzz_parser fuzz/fuzz_parser.cpp)
  target_compile_options(fuzz_parser PRIVATE -fsanitize=fuzzer)
  target_link_options(fuzz_parser PRIVATE -fsanitize=fuzzer)
  target_link_libraries(fuzz_parser PRIVATE core)
else()
  add_executable(fuzz_parser fuzz/fuzz_parser.cpp fuzz/standalone_main.cpp)
  target_link_libraries(fuzz_parser PRIVATE core)
  add_test(NAME fuzz_parser_smoke
           COMMAND fuzz_parser --random 200000 ${CMAKE_CURRENT_SOURCE_DIR}/fuzz/seeds)
endif()

# not with sanitizers, they replace operator new
if(NOT SANITIZE)
  add_executable(no_allocation_test test_no_allocation.cpp ../src/apps/alloc_counter.cpp)
  target_link_libraries(no_allocation_test PRIVATE core GTest::gtest)
  add_test(NAME no_allocation_on_the_hot_path COMMAND no_allocation_test)
endif()
