# korz-epaper

ZMK module: status screen and refresh policy for a small e-paper display (tested: WeAct 1.54" 200x200,
SSD1681, on the dongle of the korz keyboard). Everything that draws on the e-paper lives here, so the
screen can be changed or replaced without touching the keymap, the lights or the sensors.

| File | What it is |
|---|---|
| `src/epd_screen.c` | The status screen: output (USB / Bluetooth), profile, battery, the layers on a sphere with the volume arc (korz-media), the two keyboard halves. One block per widget; add a widget by copying one. |
| `src/epd_layout.h` | Where everything goes on the 200x200 panel: one number per position |
| `src/epd_icons.c/.h` | The pictures (generated, see below). |
| `src/epd_refresh.c/.h` | Refresh policy: partial updates stay local; a clean-up of just the changed area (black, white, redraw) runs after a pause or a number of changes. |
| `tools/gen_icons.py`, `tools/sphere.py` | Regenerate the pictures (Pillow + numpy). The sources of the old OLED icons are in `tools/legacy-icons`. |

## Use

1. West manifest: add this repo as a project (see the config repo's `config/west.yml`).
2. The wiring (SPI pins, `zephyr,display`, the `partial` refresh profile) belongs to your shield; the
   korz config repo has it in `boards/shields/korzdongle_addons/korzdongle_epaper.overlay`.
3. In the shield's `.conf`:
   ```
   CONFIG_SSD16XX=y
   CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM=y
   CONFIG_KORZ_EPD_SCREEN=y
   ```

## The picture follows the dongle (`KORZ_EPD_ORIENT`)

With korz-imu, when the dongle is turned and then held still (see `IMU_FLIP_DELAY_MS`), the whole screen is drawn again turned
by 0, 90, 180 or 270 degrees clockwise, in one update. The fast driver does the turn when LVGL writes the
picture (`epd_set_rotation`, tested with `sh tests/host/run.sh`). Which position means which turn: `IMU_POSE*` in
config/imu_config.h. Off: `CONFIG_KORZ_EPD_ORIENT=n`. The mounting of the panel (`rotation = <180>`) is separate.

## Settings (Kconfig)

| Symbol | Default | |
|---|---|---|
| `KORZ_EPD_REFRESH` | y | Clean-up policy on/off (needs the SSD1681 node) |
| `KORZ_EPD_CLEAN_LOCAL` | y | Clean only the changed area; n = whole panel flashes |
| `KORZ_EPD_SCREEN` | | The status screen above (needs `ZMK_DISPLAY_STATUS_SCREEN_CUSTOM`) |
| `KORZ_EPD_SIDES` | y (dongle) | Two small keyboards at the bottom: keys = half connected, dashed contour with a cross = not. Which half is which is learned from the first key pressed on it |
| `KORZ_EPD_TEMP` | y | The chip temperature text under the output icon (needs korz-imu) |

## Values live in `config/epd_tune_config.h`, not in Kconfig

The `.conf` files only switch the module's parts on or off (`CONFIG_KORZ_EPD_*`). Every number is in
`config/epd_tune_config.h`; what it leaves out takes the default in `src/epd_defaults.h`, and a value out of
range stops the build with a message:

| Value | Default | Meaning |
|---|---|---|
| `EPD_FULL_IDLE_S` | 20 | Clean-up this many seconds after the last change (1..3600) |
| `EPD_FULL_AFTER_CHANGES` | 12 | ... or after this many changes in a row (0 = only when idle, 0..1000) |
| `EPD_ICON_CAL_BLINK_MS` | 0 | The caliper search icon blinks this often while the caliper is hunted (korz-conn); 0 = steady, else 500..10000. Each blink is a panel update |
| `EPD_SIDES_POLL_MS` | 500 | How often the connection of the halves is checked (100..5000) |

(They were `CONFIG_KORZ_EPD_FULL_IDLE_S`, `CONFIG_KORZ_EPD_FULL_AFTER_CHANGES` and
`CONFIG_KORZ_EPD_SIDES_POLL_MS` in the `.conf` files; remove those lines there.)

## Your own icons, places and the temperature text (`config/epd_icons_config.h`)

Copy `epd_icons_config.h` from this folder to your config folder. Everything in it is optional; without the
file the built-in icons and places are used. It holds:

* **a switch**: `EPD_ICONS_CUSTOM 0` (all built-in) or `1` (the icons switched on below);
* **the list of icons** (49 slots: battery, output, profile, sphere, arc, halves, caliper), each with
  `EPD_ICON_<NAME>_W`, `_H`, `_INVERT` and `_CUSTOM`. The bytes of an icon go into their own plain file,
  `config/widgets/<name>.inc` (e.g. `config/widgets/cal_ready.inc`), pasted as
  [image2cpp](https://javl.github.io/image2cpp/) writes them (horizontal, 1 bit per pixel; no backslashes).
  A `.inc` file that exists switches its icon on by itself (`_CUSTOM 0` turns it off again);
* **the place of every picture**: the pixel of its upper left corner (`EPD_CAL_X`, `EPD_CAL_Y`, ...);
* **the temperature text**: sample time, averaging, step and offset (`EPD_TEMP_*`).

A wrong number of bytes stops the build with "the pasted icon bytes do not fit W x H". Check an icon first with
`python3 tools/icon_preview.py config/epd_icons_config.h` (text) or `... --screen screen.png` (the whole screen).
The temperature (`CONFIG_KORZ_EPD_TEMP`, needs korz-imu) is the chip temperature averaged over a minute and
redrawn only when it moved by `EPD_TEMP_STEP_MC`, so sensor noise does not refresh the panel.

## Changing the built-in pictures

`python3 tools/gen_icons.py` rewrites `src/epd_icons.c/.h` (pictures are 1-bit LVGL 9 images). The layer
sphere is drawn by `tools/sphere.py` (preview: `docs/layer-sphere.png`): row order, font, sizes and the
dither at the rim are constants at its top. The layer order is the one of the keymap: 0 BASE, 1 NUMB,
2 MOUSE, 3 FUNC. A new icon also needs a line in `tools/gen_icon_slots.py` (`python3 tools/gen_icon_slots.py`
rewrites `src/epd_icon_slots.h` and `src/epd_icons_custom.c`). The font of the temperature text is
`src/fonts/epd_font_temp.c` (lv_font_conv, GNU Unifont 16 px, characters ` +-.0123456789CF` and the degree sign).

## Fast driver (CONFIG_KORZ_EPD_FAST)

An opt-in replacement for Zephyr's stock ssd16xx driver, for the SSD1681 only. Same devicetree node,
so the overlay stays as it is.

```
CONFIG_SSD16XX=n
CONFIG_KORZ_EPD_FAST=y
```

What it does differently:

- Updates only the pixels that changed, with a waveform of **one frame** instead of the factory's
  ~17, one scan per drive pass (default 8 black + 8 white passes).
- Two planes carry an instruction per pixel (hold / to black / to white), so unchanged pixels get no
  voltage at all.
- Keeps the panel supply on between scans and sends only the changed box over SPI.
- When the screen has been quiet (default 400 ms) it drives the changed box a few extra passes
  ("polish") and powers the panel supply off. Any new write interrupts it.
- A normal flashing full refresh at boot and after `EPD_TUNE_FLASH_DEFAULT` fast updates.
- Any SPI/BUSY error makes the next update a full refresh.

Tunables, all in `config/epd_tune_config.h` (Kconfig only has the on/off switch `CONFIG_KORZ_EPD_FAST`):
`EPD_TUNE_BLACK_DEFAULT`, `_WHITE_`, `_POLISH_`, `_DELAY_`, `_FRAME_`, `_BORDER_`, `_FLASH_DEFAULT`;
`EPD_TUNE_ENABLE 0` leaves out the live tuning (`&epdt`) so the driver always runs on the defaults. Raising `mipi-max-frequency` in the overlay from 1 MHz to
about 4 MHz shortens the transfers (the controller accepts up to 20 MHz for writes).
`KORZ_EPD_REFRESH` is switched off by it (its clean-up is replaced by the polish pass).

The log (`LOG_INF`) prints one line per update: pixels, box, scans, bytes, milliseconds.

Safety and limits: only the volatile commands are sent (never the OTP programming ones), but custom
waveforms are outside the maker's specification: watch for image retention and keep the pulse counts
moderate. The core (`src/epd_fast_core.c`) is tested on the host against a model of the controller:
`sh tests/host/run.sh`.

### Tuning from the keyboard (`&epdt`)

With `CONFIG_KORZ_EPD_FAST=y` the driver's settings can be changed while it runs, to find what your
panel likes without a build per try. Include the bindings and use the behavior in the keymap:

```
#include <behaviors/epd_tune.dtsi>
#include <dt-bindings/korz/epd_tune.h>
...
&epdt EPDT_BLACK EPDT_UP     &epdt EPDT_BLACK EPDT_DOWN
&epdt EPDT_ALL EPDT_TEST     /* inverts the screen and back with the current settings */
&epdt EPDT_ALL EPDT_FLASH_NOW  /* full refresh now, the kind EPDT_FMODE picks */
&epdt EPDT_ALL EPDT_TYPE     /* types "b8 w8 p6 d400 f2 r128 n60 s4000 e8 h0 c10 m1" into the computer */
&epdt EPDT_ALL EPDT_DEFAULT  /* all back to the boot values */
```

What: `EPDT_BLACK`, `_WHITE`, `_POLISH`, `_DELAY`, `_FRAME`, `_BORDER`, `_FLASH`, `_SPI`, `_SWEEP`,
`_WHITEN`, `_CLEAN`, `_FMODE`. Action:
`EPDT_UP`, `EPDT_DOWN`, `EPDT_DEFAULT`. A change is used from the next screen update. Limits, steps
and what each setting does to the panel are in `epd_tune_config.h` (copy it to `config/`). The values
are RAM only: a reset or power-off brings back the `EPD_TUNE_*_DEFAULT` values and the overlay's SPI clock.
When you are happy, copy what `EPDT_TYPE` printed into the `EPD_TUNE_*_DEFAULT` lines of `epd_tune_config.h` (letters:
b black, w white, p polish, d delay, f frame, r border, n flash after, s SPI kHz, e sweep every,
h whiten pulses, c clean pulses, m flash mode 0 factory / 1 own clean).

### Desk buddy (`CONFIG_KORZ_EPD_BUDDY`, values in `config/buddy_config.h`)

After a quiet time the screen shows eyes (rounded shapes drawn with LVGL, no bitmaps; `BUDDY_INVERT 1` = dark eyes on a light screen, `0` = light on dark; `BUDDY_EYE_SHADE`/`BUDDY_BG_SHADE` 0..255 set the greys, which a 1-bit panel rounds to black or white; the resting screen uses the background shade):

| Quiet time (defaults) | What the screen does |
|---|---|
| 0 - 5 min | the normal screen |
| 5 min, 30 s | wandering eyes: look around, blink now and then |
| then 60 s | sleepy, then closed eyes with a `zZ` |
| 6.5 min on | black, resting |

Movement of the dongle (korz-imu calls `korz_buddy_motion()`) wakes the eyes with surprise for 2 s, then
random moods for 10 s, then the normal screen. A key press counts as activity; ESC, any key
(`BUDDY_ANY_KEY_INTERRUPTS`) or the interrupt layer becoming active (`BUDDY_INTERRUPT_LAYER`, the mouse
layer by default) bring the normal screen back at once. The calculator blocks the eyes while it is on.

Keys (keymap: `#include <dt-bindings/korz/buddy.h>` and `#include <behaviors/buddy.dtsi>`):
`&buddy BUDDY_MOOD` (eyes with the next mood: neutral, happy, tired, surprised, wide, sleepy; after the last
one the normal screen), `BUDDY_OFF`, `BUDDY_ON`, `BUDDY_TOGGLE` (no eyes on their own).

Pacing: every pose is one partial refresh, so a new picture is never drawn sooner than
`BUDDY_MIN_FRAME_MS` (800 ms). The state machine (`src/buddy_core.c`) is plain C, tested with `sh tests/run.sh`.

### Caliper status (`CONFIG_KORZ_EPD_CALIPER`, with korz-caliper)

A small caliper between the two halves. Nothing while the bridge is off (`&cal CAL_ONOFF`); dotted
while it searches for the device; solid when readings arrive; solid with a funnel (`\ /`) on top
when they go into the calculator instead of the computer.

### Connections screen (`CONFIG_KORZ_EPD_CONN`, with korz-conn)

`&conn CONN_TOGGLE` (korz-conn) turns the whole screen into the connections screen: a title bar, up to 8 rows
(menu, hosts or devices) with the cursor row inverted, a line for the name being typed or a question, and two lines of
hints. korz-conn decides what is shown; this only draws it. The eyes are blocked while it is on.

### Calculator screen (`CONFIG_KORZ_EPD_CALC`, with korz-calc)

While calculator mode is on, the whole screen becomes a Casio-style calculator:

- a black status bar: `DEG`/`RAD`, `INS`/`OVR`, `2nd` when waiting, `M` (memory), `C` (caliper
  reading), `PASS`, and the picked history line (`3/10`) on the right;
- the last 4 calculations: expression (16 px) above, result (20 px) on the right. The line picked
  with the history keys is drawn inverted; the list scrolls to keep it in view, and a marker on the
  right edge shows where you are when there are more than fit;
- a rule, then the line being edited in bold 23 px (14 columns) with its cursor: a thin bar when
  typing inserts, an underline when it overwrites. A longer line scrolls to keep the cursor in
  view; an error message replaces the line until the next key.

`&calc CALC_CONV_OPEN` puts the converter window over it: the group on top, then two lines of
number and unit; the field that has the focus is drawn inverted. On the group or a unit,
`CALC_RIGHT` opens a drop-down list on the left (75% x 80% of the screen): names right aligned, the
selection fixed in the centre band, the unit the other line uses in bold and underlined.

Every key press is one partial refresh of the fields that changed. The sizes are in
`src/epd_layout.h` (`EPD_CALC_*`); the fonts are in `src/fonts/` (see `NOTICE.md`).

## Notes

- Widgets only call `lv_image_set_src` when the picture really changes (a change is a panel refresh).
- Not here on purpose: anything about lights (keyfx), the motion sensor (korz-imu), the joystick (korz-joystick).
- The old OLED icons (battery, output, profile) come from HellTM's custom widgets (MIT).
