cmake_minimum_required(VERSION 3.14)
project(ProgramAPP)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
)
FetchContent_MakeAvailable(json)

FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/heads/main.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(ProgramAPP main.cpp)
target_link_libraries(ProgramAPP PRIVATE nlohmann_json::nlohmann_json)

add_executable(RunTests tests.cpp)

target_compile_definitions(RunTests PRIVATE UNIT_TESTING)
target_link_libraries(RunTests PRIVATE GTest::gtest GTest::gtest_main nlohmann_json::nlohmann_json)

include(GoogleTest)
gtest_discover_tests(RunTests)
