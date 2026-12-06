/*******************************************************************************
 * Size: 14 px
 * Bpp: 4
 * Source: LVGL built-in Montserrat Medium and DejaVu Sans fonts.
 ******************************************************************************/

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl.h"
#endif

#ifndef PANEL_GLYPHS_14
#define PANEL_GLYPHS_14 1
#endif

#if PANEL_GLYPHS_14

/*-----------------
 *    BITMAPS
 *----------------*/

/*Store the image of the glyphs*/
static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {
    /* U+00CB "Ë" */
    0x0, 0xd3, 0x4c, 0x0, 0x0, 0x61, 0x15, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x8f, 0xff, 0xff, 0xf6,
    0x8e, 0x44, 0x44, 0x41, 0x8e, 0x0, 0x0, 0x0,
    0x8e, 0x0, 0x0, 0x0, 0x8f, 0xff, 0xff, 0xc0,
    0x8e, 0x33, 0x33, 0x20, 0x8e, 0x0, 0x0, 0x0,
    0x8e, 0x0, 0x0, 0x0, 0x8e, 0x44, 0x44, 0x42,
    0x8f, 0xff, 0xff, 0xf9,

    /* U+00EB "ë" */
    0x0, 0x88, 0xe, 0x20, 0x0, 0x33, 0x6, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x8e, 0xfc, 0x40,
    0xa, 0xd5, 0x38, 0xf4, 0x2f, 0x20, 0x0, 0x8c,
    0x5f, 0xee, 0xee, 0xff, 0x5f, 0x21, 0x11, 0x11,
    0x2f, 0x70, 0x0, 0x10, 0x9, 0xf8, 0x46, 0xe4,
    0x0, 0x7d, 0xfe, 0x80,

    /* U+0394 "Δ" */
    0x0, 0x3, 0xfc, 0x0, 0x0, 0x0, 0x9, 0xaf,
    0x20, 0x0, 0x0, 0xf, 0x3a, 0x80, 0x0, 0x0,
    0x5e, 0x5, 0xe0, 0x0, 0x0, 0xc8, 0x0, 0xe5,
    0x0, 0x2, 0xf2, 0x0, 0x9b, 0x0, 0x8, 0xd0,
    0x0, 0x3f, 0x10, 0xe, 0x70, 0x0, 0xe, 0x70,
    0x4f, 0x42, 0x22, 0x2a, 0xe0, 0xbf, 0xff, 0xff,
    0xff, 0xf4,

    /* U+03B4 "δ" */
    0x0, 0x9e, 0xfe, 0x90, 0x6, 0xe3, 0x12, 0x40,
    0x3, 0xf9, 0x40, 0x0, 0x1, 0x91, 0x29, 0x80,
    0xb, 0x50, 0x0, 0xd5, 0x1f, 0x20, 0x0, 0x9a,
    0x2f, 0x20, 0x0, 0x9c, 0xf, 0x60, 0x0, 0xd9,
    0x9, 0xe4, 0x29, 0xf2, 0x0, 0x9e, 0xfc, 0x30
};


/*---------------------
 *  GLYPH DESCRIPTION
 *--------------------*/

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 reserved */,
    {.bitmap_index = 0, .adv_w = 150, .box_w = 8, .box_h = 13, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 52, .adv_w = 137, .box_w = 8, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 96, .adv_w = 153, .box_w = 10, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 146, .adv_w = 137, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0}
};

/*---------------------
 *  CHARACTER MAPPING
 *--------------------*/

static const uint16_t unicode_list_0[] = {
    0x0, 0x20, 0x2c9, 0x2e9
};

/*Collect the unicode lists and glyph_id offsets*/
static const lv_font_fmt_txt_cmap_t cmaps[] =
{
    {
        .range_start = 203, .range_length = 746, .glyph_id_start = 1,
        .unicode_list = unicode_list_0, .glyph_id_ofs_list = NULL, .list_length = 4, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
    }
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
    .kern_dsc = NULL,
    .kern_scale = 0,
    .cmap_num = 1,
    .bpp = 4,
    .kern_classes = 0,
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
const lv_font_t panel_glyphs_14 = {
#else
lv_font_t panel_glyphs_14 = {
#endif
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,    /*Function pointer to get glyph's data*/
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,    /*Function pointer to get glyph's bitmap*/
    .line_height = 13,          /*The maximum line height required by the font*/
    .base_line = 0,             /*Baseline measured from the bottom of the line*/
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



#endif /*#if PANEL_GLYPHS_14*/
