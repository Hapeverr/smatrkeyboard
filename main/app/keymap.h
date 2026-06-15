#ifndef SMARTKB_KEYMAP_H
#define SMARTKB_KEYMAP_H

#include "bsp_system.h"

#ifdef __cplusplus
extern "C" {
#endif

#define KC_NO        0x00
#define KC_FN        0xF0

#define KC_A         0x04
#define KC_B         0x05
#define KC_C         0x06
#define KC_D         0x07
#define KC_E         0x08
#define KC_F         0x09
#define KC_G         0x0A
#define KC_H         0x0B
#define KC_I         0x0C
#define KC_J         0x0D
#define KC_K         0x0E
#define KC_L         0x0F
#define KC_M         0x10
#define KC_N         0x11
#define KC_O         0x12
#define KC_P         0x13
#define KC_Q         0x14
#define KC_R         0x15
#define KC_S         0x16
#define KC_T         0x17
#define KC_U         0x18
#define KC_V         0x19
#define KC_W         0x1A
#define KC_X         0x1B
#define KC_Y         0x1C
#define KC_Z         0x1D

#define KC_1         0x1E
#define KC_2         0x1F
#define KC_3         0x20
#define KC_4         0x21
#define KC_5         0x22
#define KC_6         0x23
#define KC_7         0x24
#define KC_8         0x25
#define KC_9         0x26
#define KC_0         0x27

#define KC_ENTER     0x28
#define KC_ESC       0x29
#define KC_BSPACE    0x2A
#define KC_TAB       0x2B
#define KC_SPACE     0x2C
#define KC_MINUS     0x2D
#define KC_EQUAL     0x2E
#define KC_LBRACKET  0x2F
#define KC_RBRACKET  0x30
#define KC_BSLASH    0x31
#define KC_SEMICOLON 0x33
#define KC_QUOTE     0x34
#define KC_GRAVE     0x35
#define KC_COMMA     0x36
#define KC_DOT       0x37
#define KC_SLASH     0x38
#define KC_CAPSLOCK  0x39

#define KC_F1        0x3A
#define KC_F2        0x3B
#define KC_F3        0x3C
#define KC_F4        0x3D
#define KC_F5        0x3E
#define KC_F6        0x3F
#define KC_F7        0x40
#define KC_F8        0x41
#define KC_F9        0x42
#define KC_F10       0x43
#define KC_F11       0x44
#define KC_F12       0x45
#define KC_PSCREEN   0x46
#define KC_PAUSE     0x48
#define KC_INSERT    0x49
#define KC_HOME      0x4A
#define KC_PAGEUP    0x4B
#define KC_DELETE    0x4C
#define KC_END       0x4D
#define KC_PAGEDOWN  0x4E
#define KC_RIGHT     0x4F
#define KC_LEFT      0x50
#define KC_DOWN      0x51
#define KC_UP        0x52

#define MOD_LCTRL    0x01
#define MOD_LSHIFT   0x02
#define MOD_LALT     0x04
#define MOD_LGUI     0x08
#define MOD_RCTRL    0x10
#define MOD_RSHIFT   0x20
#define MOD_RALT     0x40
#define MOD_RGUI     0x80

typedef struct {
    uint8_t keycode;
    uint8_t modifier;
} smartkb_key_t;

static const smartkb_key_t g_keymap[ROW_NUM][COL_NUM] = {
    {
        {KC_ESC, 0}, {KC_F1, 0}, {KC_F2, 0}, {KC_F3, 0}, {KC_F4, 0},
        {KC_F5, 0}, {KC_F6, 0}, {KC_F7, 0}, {KC_F8, 0}, {KC_F9, 0},
        {KC_F10, 0}, {KC_F11, 0}, {KC_F12, 0}, {KC_NO, 0},
        {KC_PSCREEN, 0}, {KC_PAUSE, 0}, {KC_DELETE, 0},
    },
    {
        {KC_GRAVE, 0}, {KC_1, 0}, {KC_2, 0}, {KC_3, 0}, {KC_4, 0},
        {KC_5, 0}, {KC_6, 0}, {KC_7, 0}, {KC_8, 0}, {KC_9, 0},
        {KC_0, 0}, {KC_MINUS, 0}, {KC_EQUAL, 0}, {KC_BSPACE, 0},
        {KC_NO, 0}, {KC_HOME, 0}, {KC_INSERT, 0},
    },
    {
        {KC_TAB, 0}, {KC_Q, 0}, {KC_W, 0}, {KC_E, 0}, {KC_R, 0},
        {KC_T, 0}, {KC_Y, 0}, {KC_U, 0}, {KC_I, 0}, {KC_O, 0},
        {KC_P, 0}, {KC_LBRACKET, 0}, {KC_RBRACKET, 0}, {KC_BSLASH, 0},
        {KC_NO, 0}, {KC_PAGEUP, 0}, {KC_NO, 0},
    },
    {
        {KC_CAPSLOCK, 0}, {KC_A, 0}, {KC_S, 0}, {KC_D, 0}, {KC_F, 0},
        {KC_G, 0}, {KC_H, 0}, {KC_J, 0}, {KC_K, 0}, {KC_L, 0},
        {KC_SEMICOLON, 0}, {KC_QUOTE, 0}, {KC_ENTER, 0}, {KC_NO, 0},
        {KC_NO, 0}, {KC_PAGEDOWN, 0}, {KC_NO, 0},
    },
    {
        {KC_NO, MOD_LSHIFT}, {KC_Z, 0}, {KC_X, 0}, {KC_C, 0}, {KC_V, 0},
        {KC_B, 0}, {KC_N, 0}, {KC_M, 0}, {KC_COMMA, 0}, {KC_DOT, 0},
        {KC_SLASH, 0}, {KC_NO, MOD_RSHIFT}, {KC_NO, 0}, {KC_NO, 0},
        {KC_UP, 0}, {KC_END, 0}, {KC_NO, 0},
    },
    {
        {KC_NO, MOD_LCTRL}, {KC_NO, MOD_LGUI}, {KC_NO, MOD_LALT},
        {KC_SPACE, 0}, {KC_NO, 0}, {KC_NO, 0}, {KC_NO, 0}, {KC_NO, 0},
        {KC_NO, 0}, {KC_NO, 0}, {KC_NO, 0}, {KC_NO, MOD_RALT},
        {KC_NO, MOD_RGUI}, {KC_FN, 0}, {KC_NO, MOD_RCTRL},
        {KC_LEFT, 0}, {KC_DOWN, 0},
    },
};

static inline smartkb_key_t keymap_get(uint8_t row, uint8_t col)
{
    if (row >= ROW_NUM || col >= COL_NUM) {
        return (smartkb_key_t){KC_NO, 0};
    }

    return g_keymap[row][col];
}

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_KEYMAP_H */
