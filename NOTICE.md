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
