/*******************************************************************************
 * Size: 15 px
 * Bpp: 1
 * Opts: --font /tmp/wt/modules/lib/gui/lvgl/demos/multilang/assets/fonts/Montserrat-SemiBold.ttf --symbols  %*+-./0123456789=ACEMPSor --size 15 --bpp 1 --format lvgl --no-compress --lv-include lvgl.h -o epd_font_calc_small.c
 ******************************************************************************/

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl.h"
#endif

#ifndef EPD_FONT_CALC_SMALL
#define EPD_FONT_CALC_SMALL 1
#endif

#if EPD_FONT_CALC_SMALL

/*-----------------
 *    BITMAPS
 *----------------*/

/*Store the image of the glyphs*/
static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {
    /* U+0020 " " */
    0x0,

    /* U+0025 "%" */
    0x70, 0xc8, 0x88, 0x89, 0x88, 0xb0, 0x76, 0xe0,
    0x71, 0xd, 0x11, 0x91, 0x11, 0x13, 0xe,

    /* U+002A "*" */
    0x27, 0xdd, 0xf2, 0x0,

    /* U+002B "+" */
    0x18, 0x18, 0x18, 0xff, 0x18, 0x18, 0x18,

    /* U+002D "-" */
    0xf0,

    /* U+002E "." */
    0xc0,

    /* U+002F "/" */
    0xc, 0x30, 0x86, 0x18, 0x43, 0xc, 0x61, 0x84,
    0x30, 0xc2, 0x0,

    /* U+0030 "0" */
    0x3e, 0x31, 0xb0, 0x78, 0x3c, 0x1e, 0xf, 0x7,
    0x83, 0x63, 0x1f, 0x0,

    /* U+0031 "1" */
    0xf3, 0x33, 0x33, 0x33, 0x33,

    /* U+0032 "2" */
    0x7c, 0xc6, 0x6, 0x6, 0xe, 0x1c, 0x38, 0x30,
    0x60, 0xff,

    /* U+0033 "3" */
    0x7f, 0x1, 0x81, 0x81, 0x80, 0xe0, 0x1c, 0x6,
    0x3, 0x63, 0xbf, 0x0,

    /* U+0034 "4" */
    0x6, 0x3, 0x1, 0x80, 0xe0, 0x73, 0x18, 0xcf,
    0xfc, 0xc, 0x3, 0x0, 0xc0,

    /* U+0035 "5" */
    0x7e, 0x60, 0x60, 0x60, 0x7c, 0x7, 0x3, 0x3,
    0xc7, 0xfc,

    /* U+0036 "6" */
    0x1e, 0x60, 0x40, 0xc0, 0xfe, 0xe7, 0xc3, 0xc3,
    0x67, 0x3c,

    /* U+0037 "7" */
    0xff, 0xc3, 0xc6, 0x6, 0x4, 0xc, 0xc, 0x18,
    0x18, 0x30,

    /* U+0038 "8" */
    0x3c, 0x61, 0xb0, 0xd8, 0x67, 0xe7, 0x1f, 0x7,
    0x83, 0x63, 0x1f, 0x0,

    /* U+0039 "9" */
    0x3c, 0xe2, 0xc3, 0xc3, 0xe7, 0x7f, 0x3, 0x2,
    0x6, 0x78,

    /* U+003D "=" */
    0xfe, 0x0, 0x7, 0xf0,

    /* U+0041 "A" */
    0xe, 0x1, 0xc0, 0x6c, 0xd, 0x81, 0x18, 0x63,
    0xf, 0xf3, 0x6, 0x60, 0x78, 0xc,

    /* U+0043 "C" */
    0x1f, 0x8c, 0x26, 0x3, 0x0, 0xc0, 0x30, 0xc,
    0x1, 0x80, 0x70, 0x87, 0xe0,

    /* U+0045 "E" */
    0xff, 0xc0, 0xc0, 0xc0, 0xfe, 0xc0, 0xc0, 0xc0,
    0xc0, 0xff,

    /* U+004D "M" */
    0xc0, 0x3e, 0x7, 0xe0, 0x7f, 0xf, 0xd9, 0xbd,
    0x9b, 0xcf, 0x3c, 0x63, 0xc6, 0x3c, 0x3,

    /* U+0050 "P" */
    0xfe, 0x61, 0xb0, 0x78, 0x3c, 0x1e, 0x1b, 0xf9,
    0x80, 0xc0, 0x60, 0x0,

    /* U+0053 "S" */
    0x3e, 0xc2, 0xc0, 0xe0, 0xfc, 0x3f, 0x7, 0x3,
    0xc3, 0xfc,

    /* U+006F "o" */
    0x3e, 0x31, 0xb0, 0x78, 0x3c, 0x1e, 0xd, 0x8c,
    0x7c,

    /* U+0072 "r" */
    0xff, 0x31, 0x8c, 0x63, 0x18
};


/*---------------------
 *  GLYPH DESCRIPTION
 *--------------------*/

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 reserved */,
    {.bitmap_index = 0, .adv_w = 66, .box_w = 1, .box_h = 1, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1, .adv_w = 206, .box_w = 12, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 16, .adv_w = 100, .box_w = 5, .box_h = 5, .ofs_x = 1, .ofs_y = 6},
    {.bitmap_index = 20, .adv_w = 142, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 2},
    {.bitmap_index = 27, .adv_w = 92, .box_w = 4, .box_h = 1, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 28, .adv_w = 59, .box_w = 2, .box_h = 1, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 29, .adv_w = 89, .box_w = 6, .box_h = 14, .ofs_x = 0, .ofs_y = -1},
    {.bitmap_index = 40, .adv_w = 162, .box_w = 9, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 52, .adv_w = 91, .box_w = 4, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 57, .adv_w = 140, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 67, .adv_w = 140, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 79, .adv_w = 163, .box_w = 10, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 92, .adv_w = 140, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 102, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 112, .adv_w = 146, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 122, .adv_w = 156, .box_w = 9, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 134, .adv_w = 150, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 144, .adv_w = 142, .box_w = 7, .box_h = 4, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 148, .adv_w = 180, .box_w = 11, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 162, .adv_w = 174, .box_w = 10, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 175, .adv_w = 161, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 185, .adv_w = 229, .box_w = 12, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 200, .adv_w = 174, .box_w = 9, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 212, .adv_w = 151, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 222, .adv_w = 155, .box_w = 9, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 231, .adv_w = 101, .box_w = 5, .box_h = 8, .ofs_x = 1, .ofs_y = 0}
};

/*---------------------
 *  CHARACTER MAPPING
 *--------------------*/

static const uint16_t unicode_list_0[] = {
    0x0, 0x5, 0xa, 0xb, 0xd, 0xe, 0xf, 0x10,
    0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18,
    0x19, 0x1d, 0x21, 0x23, 0x25, 0x2d, 0x30, 0x33,
    0x4f, 0x52
};

/*Collect the unicode lists and glyph_id offsets*/
static const lv_font_fmt_txt_cmap_t cmaps[] =
{
    {
        .range_start = 32, .range_length = 83, .glyph_id_start = 1,
        .unicode_list = unicode_list_0, .glyph_id_ofs_list = NULL, .list_length = 26, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
    }
};

/*-----------------
 *    KERNING
 *----------------*/


/*Map glyph_ids to kern left classes*/
static const uint8_t kern_left_class_mapping[] =
{
    0, 0, 1, 2, 3, 3, 4, 5,
    6, 0, 7, 8, 9, 10, 11, 12,
    13, 6, 0, 14, 15, 16, 0, 17,
    18, 19, 20
};

/*Map glyph_ids to kern right classes*/
static const uint8_t kern_right_class_mapping[] =
{
    0, 0, 1, 2, 3, 3, 4, 5,
    6, 7, 8, 9, 10, 11, 6, 12,
    13, 14, 0, 15, 16, 17, 17, 17,
    18, 19, 20
};

/*Kern values between classes*/
static const int8_t kern_class_values[] =
{
    -30, -12, 5, 7, 0, 0, -5, 2,
    2, 8, 5, -4, 5, 0, 0, 0,
    0, 0, 6, 0, 7, 5, -2, -8,
    -32, 1, 6, 5, 0, -3, 0, 7,
    0, 7, -23, 0, 0, 2, -4, 19,
    -8, -2, 0, -2, 0, 1, -5, -4,
    -5, 1, 0, -2, 0, 0, -5, 1,
    0, -4, 2, 0, -16, -8, -2, 0,
    23, -3, -4, 2, 2, -1, 0, -4,
    2, 0, 8, -5, 0, 2, -2, 0,
    0, 0, -17, -23, -17, -5, 7, 0,
    0, -16, 0, 2, -6, 0, -10, -5,
    0, -5, -16, -16, 0, 1, 1, -3,
    -5, 0, 0, 0, -2, 0, 0, -1,
    0, 0, -2, 0, 0, 0, 0, 0,
    2, 0, -1, 2, 2, 0, 0, 0,
    0, -4, 0, 0, 0, 0, 0, 0,
    0, 0, -2, 0, -2, 0, 0, 0,
    0, 0, 0, -1, -1, 0, -2, -2,
    0, 0, 0, 0, 0, 0, 0, 0,
    -7, -5, 2, 5, 6, 0, -6, 0,
    -2, 0, 0, -11, 2, -1, 0, 2,
    0, -1, 4, 0, -2, -2, 0, 0,
    0, 0, 0, -1, -1, 0, -1, -3,
    0, 0, 0, 0, 0, 0, 0, 0,
    -5, -2, 1, 2, 2, 0, 0, 0,
    0, 0, 0, -1, 0, 0, 1, 0,
    0, 0, 2, 0, 0, 6, -12, -12,
    -10, -5, 2, 0, -2, -16, -4, 0,
    -4, 0, -15, -4, 0, -1, -12, -5,
    -2, 1, 0, 2, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -1, 0,
    0, 0, 0, 0, 0, -23, -5, 8,
    7, -2, -10, 0, 2, -4, 0, -12,
    -1, -3, 4, -2, 0, 0, -1, 0,
    0, 5, 0, 3, 0, -5, 2, -1,
    0, -5, -2, 0, -3, -2, -4, -4,
    0, 0, -5, 0, 0, 0, -5, 2,
    0, -3, 0, -1, -2, -6, -1, -1,
    -1, 0, 0, 0, 0, 0, -1, 0,
    0, 0, 0, -7, -11, 0, 0, -1,
    -4, -7, -2, 0, -2, 0, -11, 0,
    -2, 0, -3, -4, 0, -5, 4, 5,
    0, 0, -2, 0, -1, 2, 0, -2,
    0, -2, 0, 0, 0, 0, 0, 0,
    -6, -4, 2, -2, 0, 0, -6, -2,
    -6, 0, 0, -6, 0, -2, -4, 0,
    0, 0, 0, 0, 0, 7, -2, -2,
    -10, 0, 1, 0, -1, -6, 0, 5,
    0, 2, -10, -5, -2, -3, -2, -1
};


/*Collect the kern class' data in one place*/
static const lv_font_fmt_txt_kern_classes_t kern_classes =
{
    .class_pair_values   = kern_class_values,
    .left_class_mapping  = kern_left_class_mapping,
    .right_class_mapping = kern_right_class_mapping,
    .left_class_cnt      = 20,
    .right_class_cnt     = 20,
};

/*--------------------
 *  ALL CUSTOM DATA
 *--------------------*/

#if LVGL_VERSION_MAJOR == 8
/*Store all the custom data of the font*/
static  lv_font_fmt_txt_glyph_cache_t cache;
#endif

#if LVGL_VERSION_MAJOR >= 8
static const lv_font_fmt_txt_dsc_t font_dsc = {
#else
static lv_font_fmt_txt_dsc_t font_dsc = {
#endif
    .glyph_bitmap = glyph_bitmap,
    .glyph_dsc = glyph_dsc,
    .cmaps = cmaps,
    .kern_dsc = &kern_classes,
    .kern_scale = 16,
    .cmap_num = 1,
    .bpp = 1,
    .kern_classes = 1,
    .bitmap_format = 0,
#if LVGL_VERSION_MAJOR == 8
    .cache = &cache
#endif
};



/*-----------------
 *  PUBLIC FONT
 *----------------*/

/*Initialize a public general font descriptor*/
#if LVGL_VERSION_MAJOR >= 8
const lv_font_t epd_font_calc_small = {
#else
lv_font_t epd_font_calc_small = {
#endif
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,    /*Function pointer to get glyph's data*/
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,    /*Function pointer to get glyph's bitmap*/
    .line_height = 14,          /*The maximum line height required by the font*/
    .base_line = 1,             /*Baseline measured from the bottom of the line*/
#if !(LVGL_VERSION_MAJOR == 6 && LVGL_VERSION_MINOR == 0)
    .subpx = LV_FONT_SUBPX_NONE,
#endif
#if LV_VERSION_CHECK(7, 4, 0) || LVGL_VERSION_MAJOR >= 8
    .underline_position = -1,
    .underline_thickness = 1,
#endif
    .dsc = &font_dsc,          /*The custom font data. Will be accessed by `get_glyph_bitmap/dsc` */
#if LV_VERSION_CHECK(8, 2, 0) || LVGL_VERSION_MAJOR >= 9
    .fallback = NULL,
#endif
    .user_data = NULL,
};



#endif /*#if EPD_FONT_CALC_SMALL*/

