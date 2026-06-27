"""Convert 16x24 font (from fonts.h) to 8x12 by OR-ing each 2x2 pixel block."""
import re
import sys

def strip_c_comments(text):
    """Remove C-style comments (// and /* */) so commented-out hex values don't leak."""
    # Remove /* ... */ blocks (single-line)
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.DOTALL)
    # Remove // line comments
    text = re.sub(r'//[^\n]*', '', text)
    return text


def parse_font_16x24(filepath):
    """Parse uint16_t array from a C header/source. Returns list of 95 glyphs, each [24]uint16_t."""
    with open(filepath, 'r', encoding='utf-8', errors='ignore') as f:
        text = f.read()

    # Strip comments first to avoid matching hex in commented-out code
    text = strip_c_comments(text)

    # Find all hex values (0xXXXX or 0xXXXXU)
    hex_vals = re.findall(r'0x[0-9A-Fa-f]{3,4}U?', text)
    values = [int(v.rstrip('U'), 16) for v in hex_vals]

    # 95 glyphs * 24 values = 2280 values
    if len(values) >= 2280:
        values = values[:2280]
    else:
        print(f"Error: expected at least 2280 hex values, found {len(values)}")
        sys.exit(1)

    glyphs = []
    for g in range(95):
        glyph = values[g * 24 : (g + 1) * 24]
        glyphs.append(glyph)
    return glyphs


def shrink_glyph_16x24_to_8x12(glyph_16x24):
    """Shrink one 16x24 glyph (list of 24 uint16_t) to 8x12 (list of 12 uint8_t)."""
    result = [0] * 12
    for out_row in range(12):
        out_byte = 0
        for out_col in range(8):
            # 2x2 block in source
            src_col0 = out_col * 2
            src_col1 = src_col0 + 1
            src_row0 = out_row * 2
            src_row1 = src_row0 + 1

            # Check if any of the 4 pixels is set
            pixel0 = (glyph_16x24[src_row0] >> (15 - src_col0)) & 1
            pixel1 = (glyph_16x24[src_row0] >> (15 - src_col1)) & 1
            pixel2 = (glyph_16x24[src_row1] >> (15 - src_col0)) & 1
            pixel3 = (glyph_16x24[src_row1] >> (15 - src_col1)) & 1

            if pixel0 or pixel1 or pixel2 or pixel3:
                out_byte |= (1 << (7 - out_col))

        result[out_row] = out_byte
    return result


CHAR_NAMES = {
    0: ' ', 1: '!', 2: '"', 3: '#', 4: '$', 5: '%', 6: '&', 7: '\'',
    8: '(', 9: ')', 10: '*', 11: '+', 12: ',', 13: '-', 14: '.', 15: '/',
    16: '0', 17: '1', 18: '2', 19: '3', 20: '4', 21: '5', 22: '6', 23: '7',
    24: '8', 25: '9', 26: ':', 27: ';', 28: '<', 29: '=', 30: '>', 31: '?',
    32: '@', 33: 'A', 34: 'B', 35: 'C', 36: 'D', 37: 'E', 38: 'F', 39: 'G',
    40: 'H', 41: 'I', 42: 'J', 43: 'K', 44: 'L', 45: 'M', 46: 'N', 47: 'O',
    48: 'P', 49: 'Q', 50: 'R', 51: 'S', 52: 'T', 53: 'U', 54: 'V', 55: 'W',
    56: 'X', 57: 'Y', 58: 'Z', 59: '[', 60: '\\', 61: ']', 62: '^', 63: '_',
    64: '`', 65: 'a', 66: 'b', 67: 'c', 68: 'd', 69: 'e', 70: 'f', 71: 'g',
    72: 'h', 73: 'i', 74: 'j', 75: 'k', 76: 'l', 77: 'm', 78: 'n', 79: 'o',
    80: 'p', 81: 'q', 82: 'r', 83: 's', 84: 't', 85: 'u', 86: 'v', 87: 'w',
    88: 'x', 89: 'y', 90: 'z', 91: '{', 92: '|', 93: '}', 94: '~',
}


def generate_c_file(glyphs_8x12):
    """Generate the content of display_font_8x12.c."""
    lines = []
    lines.append('#include "display_font_8x12.h"')
    lines.append('')
    lines.append('#define GLYPH(ch) [(ch) - DISPLAY_FONT_8X12_FIRST_CHAR]')
    lines.append('')
    lines.append('const uint8_t')
    lines.append('    display_font_8x12[DISPLAY_FONT_8X12_GLYPH_COUNT][DISPLAY_FONT_8X12_HEIGHT] = {')

    for i, glyph in enumerate(glyphs_8x12):
        ch = CHAR_NAMES.get(i, '?')
        if ch == '\'':
            label = "'\\''"
        elif ch == '\\':
            label = "'\\\\'"
        else:
            label = f"'{ch}'"

        hex_bytes = ', '.join(f'0x{b:02X}' for b in glyph)
        lines.append(f'    GLYPH({label}) = {{{{{hex_bytes}}}}},')

    lines.append('};')
    return '\n'.join(lines)


def generate_h_file():
    """Generate the header file content."""
    return '''#ifndef SMARTKB_DISPLAY_FONT_8X12_H
#define SMARTKB_DISPLAY_FONT_8X12_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DISPLAY_FONT_8X12_FIRST_CHAR  0x20
#define DISPLAY_FONT_8X12_LAST_CHAR   0x7E
#define DISPLAY_FONT_8X12_GLYPH_COUNT \\
    (DISPLAY_FONT_8X12_LAST_CHAR - DISPLAY_FONT_8X12_FIRST_CHAR + 1)
#define DISPLAY_FONT_8X12_WIDTH       8
#define DISPLAY_FONT_8X12_HEIGHT      12

extern const uint8_t
    display_font_8x12[DISPLAY_FONT_8X12_GLYPH_COUNT][DISPLAY_FONT_8X12_HEIGHT];

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_DISPLAY_FONT_8X12_H */
'''


def main():
    if len(sys.argv) < 2:
        # Default: use the original fonts.h
        src = r'D:\keil5project\STM32_Test\STM32_Xifeng\STM32_Xifeng\APP\fonts.h'
    else:
        src = sys.argv[1]

    print(f"Parsing font from: {src}")
    glyphs_16x24 = parse_font_16x24(src)
    print(f"Parsed {len(glyphs_16x24)} glyphs")

    glyphs_8x12 = [shrink_glyph_16x24_to_8x12(g) for g in glyphs_16x24]
    print("Converted all glyphs to 8x12")

    # Write .c file
    out_dir = r'D:\a_colleage\smatrkeyboard\components\display'
    c_content = generate_c_file(glyphs_8x12)
    c_path = out_dir + r'\display_font_8x12.c'
    with open(c_path, 'w', encoding='utf-8') as f:
        f.write(c_content)
    print(f"Written: {c_path}")

    # Write .h file
    h_content = generate_h_file()
    h_path = out_dir + r'\include\display_font_8x12.h'
    with open(h_path, 'w', encoding='utf-8') as f:
        f.write(h_content)
    print(f"Written: {h_path}")

    print("Done!")


if __name__ == '__main__':
    main()
