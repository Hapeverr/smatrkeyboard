#ifndef SMARTKB_DISPLAY_FONT_H
#define SMARTKB_DISPLAY_FONT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DISPLAY_FONT_FIRST_CHAR  0x20
#define DISPLAY_FONT_LAST_CHAR   0x7E
#define DISPLAY_FONT_GLYPH_COUNT (DISPLAY_FONT_LAST_CHAR - DISPLAY_FONT_FIRST_CHAR + 1)
#define DISPLAY_FONT_WIDTH       16
#define DISPLAY_FONT_HEIGHT      24

extern const uint16_t display_font_16x24[DISPLAY_FONT_GLYPH_COUNT][DISPLAY_FONT_HEIGHT];

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_DISPLAY_FONT_H */
