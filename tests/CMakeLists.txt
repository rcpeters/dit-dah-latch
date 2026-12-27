cmake_minimum_required(VERSION 3.16)
project(ditdah_latch_tests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../core/morse_core" "${CMAKE_CURRENT_BINARY_DIR}/morse_core")

function(add_morse_test name src)
  add_executable(${name} ${src})
  target_link_libraries(${name} PRIVATE morse_core)
  target_include_directories(${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  if(MSVC)
    target_compile_options(${name} PRIVATE /W4 /EHsc)
  else()
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME ${name} COMMAND ${name})
endfunction()

add_morse_test(test_crypto_and_password test_crypto_and_password.cpp)
add_morse_test(test_adaptive_decoder test_adaptive_decoder.cpp)
add_morse_test(test_lock_controller test_lock_controller.cpp)
