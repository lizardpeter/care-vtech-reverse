cmake_minimum_required(VERSION 3.30)
project(care_bears_reconstruction LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(care_runtime INTERFACE)
target_include_directories(care_runtime INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(care_runtime INTERFACE cxx_std_26)

include(CTest)
if(BUILD_TESTING)
  add_executable(runtime_model_tests tests/runtime_model_tests.cpp)
  target_link_libraries(runtime_model_tests PRIVATE care_runtime)
  add_test(NAME runtime_model_tests COMMAND runtime_model_tests)
endif()
