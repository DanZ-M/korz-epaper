/* korz-epaper: turn the picture on the e-paper (used by src/epd_orient.c when korz-imu reports a turn) */
#pragma once

/* 0, 90, 180 or 270 degrees clockwise, for the pixels written next (the caller redraws everything) */
int korz_epd_set_rotation(int degrees);
