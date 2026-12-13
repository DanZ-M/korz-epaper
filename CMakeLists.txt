# Always present, so a keymap that uses &epdt still builds when the display parts are switched off
# (the key then does nothing). Each part below is added only when its switch is on.
if(TRUE)
  zephyr_library()
  # ZMK's own headers (zmk/display.h ...): do not rely on another module adding them
  zephyr_library_include_directories(${APPLICATION_SOURCE_DIR}/include)
  zephyr_library_sources_ifdef(CONFIG_KORZ_EPD_FAST src/epd_fast_core.c drivers/korz_ssd1681_fast.c)
  zephyr_library_sources(src/behavior_epd_tune.c) # &epdt exists in every build; it does nothing when the tuning is off
  zephyr_library_include_directories(${ZMK_CONFIG}) # config/epd_tune_config.h
  zephyr_include_directories(include)
  zephyr_library_sources_ifdef(CONFIG_KORZ_EPD_REFRESH src/epd_refresh.c)
  zephyr_library_sources_ifdef(CONFIG_KORZ_EPD_SCREEN src/epd_screen.c src/epd_icons.c)
  zephyr_library_sources_ifdef(CONFIG_KORZ_EPD_CALC src/fonts/epd_font_calc.c src/fonts/epd_font_calc_big.c src/fonts/epd_font_calc_mid.c src/fonts/epd_font_calc_list.c)
endif()
