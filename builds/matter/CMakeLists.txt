cmake_minimum_required(VERSION 3.16)

set(EXTRA_COMPONENT_DIRS
  "${CMAKE_CURRENT_SOURCE_DIR}/../../core"
)

if(DEFINED ENV{ESP_MATTER_PATH})
  set(ESP_MATTER_PATH $ENV{ESP_MATTER_PATH})
  list(APPEND EXTRA_COMPONENT_DIRS
    "${ESP_MATTER_PATH}/components"
    "${ESP_MATTER_PATH}/connectedhomeip/connectedhomeip/config/esp32/components"
  )
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(ditdah_latch_matter)
