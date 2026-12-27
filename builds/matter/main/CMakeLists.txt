idf_component_register(
  SRCS
    "app_main.cpp"
    "matter_lock_driver.cpp"
  INCLUDE_DIRS "."
  REQUIRES
    morse_core
    driver
    esp_timer
    nvs_flash
    esp_matter
)
