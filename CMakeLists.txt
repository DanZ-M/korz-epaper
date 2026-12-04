if(CONFIG_KORZ_EPD_REFRESH OR CONFIG_KORZ_EPD_SCREEN)
  zephyr_library()
  # ZMK's own headers (zmk/display.h ...): do not rely on another module adding them
  zephyr_library_include_directories(${APPLICATION_SOURCE_DIR}/include)
  zephyr_library_sources_ifdef(CONFIG_KORZ_EPD_REFRESH src/epd_refresh.c)
  zephyr_library_sources_ifdef(CONFIG_KORZ_EPD_SCREEN src/epd_screen.c src/epd_icons.c)
endif()
