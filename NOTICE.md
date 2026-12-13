The icon set and the dog frames in `tools/legacy-icons` and (converted) `src/epd_icons.c` come from
HellTM's ZMK custom widgets (MIT license, Copyright (c) 2023 HellTM).

The fast SSD1681 driver (`src/epd_fast_core.c`, `drivers/korz_ssd1681_fast.c`):

- The partial waveform table (`ws_partial`) is the 1.54" V2 partial waveform from the Waveshare
  e-Paper library, which carries the notice: "Permission is hereby granted, free of charge, to any
  person obtaining a copy of this software and associated documentation files (the "Software"), to
  deal in the Software without restriction, including without limitation the rights to use, copy,
  modify, merge, publish, distribute, sublicense, and/or sell copies of the Software ..." (MIT
  style, Copyright (c) Waveshare team). It is patched to a one-frame drive, as described below.
- The technique (one-frame waveform, per-pixel instruction planes, analog supply kept on between
  scans, fast SPI) is from kuslota's InkBoy project and its `docs/tuning.md`, and from the
  accompanying video "Can 30 FPS E-Paper Still Be Efficient?". Only the display-driver ideas were
  used, written again here for the SSD1681; none of InkBoy's code is copied.

The calculator font (`src/fonts/epd_font_calc.c`, ASCII 0x20-0x7E at 16 px, 1 bit per pixel) is
converted from GNU Unifont (GPL-2.0-or-later with the font embedding exception, or SIL OFL 1.1,
as the Unifont project allows). Made with: `lv_font_conv --font unifont.otf -r 0x20-0x7E --size 16
--bpp 1 --format lvgl --no-compress --no-kerning --lv-include lvgl.h -o epd_font_calc.c`.

The bold and the medium calculator fonts (`epd_font_calc_big.c`: DejaVu Sans Mono Bold 23 px;
`epd_font_calc_mid.c`: DejaVu Sans Mono 20 px; ASCII 0x20-0x7E, 1 bit per pixel) are converted from
DejaVu Sans Mono (Bitstream Vera licence plus public-domain DejaVu changes; free to use, modify and
embed). Made with: `lv_font_conv --font DejaVuSansMono-Bold.ttf -r 0x20-0x7E --size 23 --bpp 1
--format lvgl --no-compress --no-kerning --lv-font-name epd_font_calc_big -o epd_font_calc_big.c`
(and `DejaVuSansMono.ttf --size 20 --lv-font-name epd_font_calc_mid`).

The drop-down list font (`epd_font_calc_list.c`: DejaVu Sans Mono 23 px, same licence and options as above, `--lv-font-name epd_font_calc_list`) is the regular weight of the bold line font.
