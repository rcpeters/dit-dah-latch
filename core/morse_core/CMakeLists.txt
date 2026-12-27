cmake_minimum_required(VERSION 3.16)

if(ESP_PLATFORM)
  idf_component_register(
    SRCS
      "src/adaptive_decoder.cpp"
      "src/crypto.cpp"
      "src/feedback_player.cpp"
      "src/lock_controller.cpp"
      "src/morse_table.cpp"
      "src/password_manager.cpp"
    INCLUDE_DIRS "include"
  )
else()
  add_library(morse_core STATIC
    src/adaptive_decoder.cpp
    src/crypto.cpp
    src/feedback_player.cpp
    src/lock_controller.cpp
    src/morse_table.cpp
    src/password_manager.cpp
  )
  target_include_directories(morse_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
  target_compile_features(morse_core PUBLIC cxx_std_17)
endif()
