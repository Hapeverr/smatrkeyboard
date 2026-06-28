/**
 * @file    keymap.h
 * @brief   6×17 键映射表 —— 物理坐标 (row,col) → HID Usage ID + 修饰键
 *
 * 本文件是键盘的"字典"。keyboard_app 扫到的物理坐标 (row, col)
 * 通过 keymap_get() 查表，翻译成 USB HID 主机能理解的键码。
 *
 * 键码来源：USB HID Usage Tables 文档，Keyboard/Keypad Page (0x07)
 * 修饰键位图：8 bit 各对应一个修饰键，用 |= 叠加
 */

#ifndef SMARTKB_KEYMAP_H
#define SMARTKB_KEYMAP_H

#include "bsp_system.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================
 * 特殊键码 —— 不是真实 USB HID Usage ID
 * ======================================================================== */

/** 空位：该物理坐标没装轴体 / 未设计按键。hid_app 遇到它直接跳过 */
#define KC_NO        0x00

/** Fn 层切换键（预留）。第一版不发射任何键码，只占位，后续实现层切换 */
#define KC_FN        0xF0   /* 0xF0 超出标准 USB HID 键码范围，不会冲突 */

/* ========================================================================
 * USB HID Usage ID 宏 —— Keyboard/Keypad Page (0x07)
 *
 * 主机收到的不是 ASCII，是这些 Usage ID。操作系统驱动负责映射到实际字符。
 * ======================================================================== */

/* ---- 字母键 A~Z (0x04~0x1D，连续) ---- */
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

/* ---- 数字行 1~0 (0x1E~0x27) ---- */
/* 注意：0 在 9 后面，不是前面！ */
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

/* ---- 编辑/功能键 ---- */
#define KC_ENTER     0x28
#define KC_ESC       0x29
#define KC_BSPACE    0x2A   /* 退格 (Backspace) */
#define KC_TAB       0x2B
#define KC_SPACE     0x2C
#define KC_MINUS     0x2D   /* - */
#define KC_EQUAL     0x2E   /* = */
#define KC_LBRACKET  0x2F   /* [ */
#define KC_RBRACKET  0x30   /* ] */
#define KC_BSLASH    0x31   /* \ (反斜杠) */
#define KC_SEMICOLON 0x33   /* ; (注意 0x32 跳过了，是 Keyboard Non-US #) */
#define KC_QUOTE     0x34   /* ' (单引号) */
#define KC_GRAVE     0x35   /* ` (反引号，Esc 下面那个) */
#define KC_COMMA     0x36   /* , */
#define KC_DOT       0x37   /* . */
#define KC_SLASH     0x38   /* / */
#define KC_CAPSLOCK  0x39

/* ---- Navigation / system keys used by the Fn layer ---- */
#define KC_PRINTSCREEN 0x46
#define KC_HOME      0x4A
#define KC_PAGEUP    0x4B
#define KC_DELETE    0x4C
#define KC_END       0x4D
#define KC_PAGEDOWN  0x4E

/* ---- F1~F12 ---- */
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

/* ---- 箭头键（右手区域已确认的 4 个） ---- */
#define KC_RIGHT     0x4F
#define KC_LEFT      0x50
#define KC_DOWN      0x51
#define KC_UP        0x52

/* ========================================================================
 * 修饰键位图 —— 一个宏对应 HID 报告第 0 字节的一个 bit
 *
 * 左/右修饰键各自独立占一个 bit，所以可以组合：
 *   MOD_LCTRL | MOD_LSHIFT = 0x03  → 左 Ctrl + 左 Shift 同时按
 *   MOD_LCTRL | MOD_RCTRL = 0x11  → 左右 Ctrl 同时按
 * ======================================================================== */

#define MOD_LCTRL    0x01   /* bit0: 左 Ctrl          */
#define MOD_LSHIFT   0x02   /* bit1: 左 Shift         */
#define MOD_LALT     0x04   /* bit2: 左 Alt           */
#define MOD_LGUI     0x08   /* bit3: 左 GUI (Win/Cmd) */
#define MOD_RCTRL    0x10   /* bit4: 右 Ctrl          */
#define MOD_RSHIFT   0x20   /* bit5: 右 Shift         */
#define MOD_RALT     0x40   /* bit6: 右 Alt           */
#define MOD_RGUI     0x80   /* bit7: 右 GUI (Win/Cmd) */

/* ========================================================================
 * 键定义结构体 & 键映射表
 *
 * 一个 smartkb_key_t 描述一个物理位置的完整含义：
 *   - keycode: 普通键的 HID Usage ID，或 KC_NO/KC_FN
 *   - modifier: 修饰键位图，普通键填 0
 *
 * 两字段可以组合：{KC_NO, MOD_LCTRL} = 纯修饰键 (如左 Ctrl)
 *                  {KC_A,  MOD_LSHIFT} = 修饰+普通 (目前 keymap 未使用)
 *                  {KC_A,  0}          = 纯普通键 (如字母 A)
 *                  {KC_NO, 0}          = 空位 (该坐标没装轴)
 * ======================================================================== */

typedef struct {
    uint8_t keycode;    /**< USB HID Usage ID，普通键用；KC_NO=空位，KC_FN=预留 */
    uint8_t modifier;   /**< 修饰键位图，该键自带的修饰键；普通键填 0 */
} smartkb_key_t;

/**
 * @brief 6×17 键映射表（第 0 维 = 行 row，第 1 维 = 列 col）
 *
 * static const = 存 flash，不占 RAM，编译时完全确定。
 *
 * 右手区域：只有 Up(4,14) / Left(5,14) / Down(5,15) / Right(5,16)
 *            四个箭头已确认，其余列均为 KC_NO 空位。
 *            不要自行添加其他系统键（Insert/Delete/Home/End/PgUp/PgDn），
 *            除非用户提供新布局图。
 */
static const smartkb_key_t g_keymap[ROW_NUM][COL_NUM] = {
    /* ---- Row 0: Esc + F1~F12 ---- */
    {
        {KC_ESC, 0}, {KC_NO, 0}, {KC_F1, 0}, {KC_F2, 0}, {KC_F3, 0},
        {KC_F4, 0}, {KC_F5, 0}, {KC_F6, 0}, {KC_F7, 0}, {KC_F8, 0},
        {KC_F9, 0}, {KC_F10, 0}, {KC_F11, 0}, {KC_F12, 0},
        {KC_PRINTSCREEN, 0}, {KC_NO, 0}, {KC_NO, 0},
    },
    /* ---- Row 1: ` 1 2 3 4 5 6 7 8 9 0 - = Backspace ---- */
    {
        {KC_GRAVE, 0}, {KC_1, 0}, {KC_2, 0}, {KC_3, 0}, {KC_4, 0},
        {KC_5, 0}, {KC_6, 0}, {KC_7, 0}, {KC_8, 0}, {KC_9, 0},
        {KC_0, 0}, {KC_MINUS, 0}, {KC_EQUAL, 0}, {KC_BSPACE, 0},
        {KC_NO, 0}, {KC_NO, 0}, {KC_NO, 0},
    },
    /* ---- Row 2: Tab Q W E R T Y U I O P [ ] \ ---- */
    {
        {KC_TAB, 0}, {KC_Q, 0}, {KC_W, 0}, {KC_E, 0}, {KC_R, 0},
        {KC_T, 0}, {KC_Y, 0}, {KC_U, 0}, {KC_I, 0}, {KC_O, 0},
        {KC_P, 0}, {KC_LBRACKET, 0}, {KC_RBRACKET, 0}, {KC_BSLASH, 0},
        {KC_NO, 0}, {KC_NO, 0}, {KC_NO, 0},
    },
    /* ---- Row 3 (Home Row): CapsLock A S D F G H J K L ; ' Enter ---- */
    {
        {KC_CAPSLOCK, 0}, {KC_A, 0}, {KC_S, 0}, {KC_D, 0}, {KC_F, 0},
        {KC_G, 0}, {KC_H, 0}, {KC_J, 0}, {KC_K, 0}, {KC_L, 0},
        {KC_SEMICOLON, 0}, {KC_QUOTE, 0}, {KC_ENTER, 0}, {KC_NO, 0},
        {KC_NO, 0}, {KC_NO, 0}, {KC_NO, 0},
    },
    /* ---- Row 4: 左Shift Z X C V B N M , . / 右Shift [空...] Up ---- */
    {
        {KC_NO, MOD_LSHIFT}, {KC_Z, 0}, {KC_X, 0}, {KC_C, 0}, {KC_V, 0},
        {KC_B, 0}, {KC_N, 0}, {KC_M, 0}, {KC_COMMA, 0}, {KC_DOT, 0},
        {KC_SLASH, 0}, {KC_NO, 0}, {KC_NO, MOD_RSHIFT}, {KC_NO, 0},
        {KC_NO, 0}, {KC_UP, 0}, {KC_NO, 0},
    },
    /* ---- Row 5: 左Ctrl 左GUI 左Alt [空...] Space [空...] 右Alt 右GUI Fn 右Ctrl Left Down Right ---- */
    {
        {KC_NO, MOD_LCTRL}, {KC_NO, MOD_LGUI}, {KC_NO, MOD_LALT},
        {KC_SPACE, 0}, {KC_SPACE, 0}, {KC_SPACE, 0}, {KC_SPACE, 0}, {KC_NO, 0},
        {KC_NO, 0}, {KC_NO, MOD_RALT}, {KC_NO, MOD_RGUI}, {KC_NO, MOD_RGUI},
        {KC_FN, 0}, {KC_NO, MOD_RCTRL}, {KC_LEFT, 0}, {KC_DOWN, 0},
        {KC_RIGHT, 0},
    },
};

/**
 * @brief 查键映射表 —— 物理坐标 (row, col) → 逻辑键定义
 *
 * static inline = 编译时内联展开，零函数调用开销。
 * 越界坐标安全返回空位 KC_NO，不会数组越界崩溃。
 *
 * @param row  行号 0~5
 * @param col  列号 0~16
 * @return     该坐标对应的 smartkb_key_t（越界时返回 {KC_NO, 0}）
 */
static inline smartkb_key_t keymap_get(uint8_t row, uint8_t col)
{
    /* 越界保护：非法坐标当空位处理，避免数组越界 */
    if (row >= ROW_NUM || col >= COL_NUM) {
        return (smartkb_key_t){KC_NO, 0};   /* C99 复合字面量：临时构造结构体返回 */
    }

    return g_keymap[row][col];
}

/**
 * @brief 调试用：HID Usage ID → 可读键名
 *
 * 队友在 Proteus 仿真时用 Virtual Terminal 看 UART0 输出，
 * 不用对照着 keymap 猜 "0x04" 是哪个键。
 *
 * @param keycode  USB HID Usage ID（如 0x04 = 'A'）
 * @return        可读键名字符串（如 "A"），未知键码返回 "?"
 */
static inline const char *keycode_name(uint8_t keycode)
{
    switch (keycode) {
    case KC_NO:        return "--";
    case KC_FN:        return "Fn";
    /* 字母 */
    case KC_A:         return "A";    case KC_B:    return "B";
    case KC_C:         return "C";    case KC_D:    return "D";
    case KC_E:         return "E";    case KC_F:    return "F";
    case KC_G:         return "G";    case KC_H:    return "H";
    case KC_I:         return "I";    case KC_J:    return "J";
    case KC_K:         return "K";    case KC_L:    return "L";
    case KC_M:         return "M";    case KC_N:    return "N";
    case KC_O:         return "O";    case KC_P:    return "P";
    case KC_Q:         return "Q";    case KC_R:    return "R";
    case KC_S:         return "S";    case KC_T:    return "T";
    case KC_U:         return "U";    case KC_V:    return "V";
    case KC_W:         return "W";    case KC_X:    return "X";
    case KC_Y:         return "Y";    case KC_Z:    return "Z";
    /* 数字 */
    case KC_1:         return "1";    case KC_2:    return "2";
    case KC_3:         return "3";    case KC_4:    return "4";
    case KC_5:         return "5";    case KC_6:    return "6";
    case KC_7:         return "7";    case KC_8:    return "8";
    case KC_9:         return "9";    case KC_0:    return "0";
    /* 编辑/功能键 */
    case KC_ENTER:     return "Enter";
    case KC_ESC:       return "Esc";
    case KC_BSPACE:    return "Bspc";
    case KC_TAB:       return "Tab";
    case KC_SPACE:     return "Spc";
    case KC_MINUS:     return "-";
    case KC_EQUAL:     return "=";
    case KC_LBRACKET:  return "[";
    case KC_RBRACKET:  return "]";
    case KC_BSLASH:    return "\\";
    case KC_SEMICOLON: return ";";
    case KC_QUOTE:     return "'";
    case KC_GRAVE:     return "`";
    case KC_COMMA:     return ",";
    case KC_DOT:       return ".";
    case KC_SLASH:     return "/";
    case KC_CAPSLOCK:  return "Caps";
    case KC_PRINTSCREEN: return "PrtSc";
    case KC_HOME:      return "Home";
    case KC_PAGEUP:    return "PgUp";
    case KC_DELETE:    return "Del";
    case KC_END:       return "End";
    case KC_PAGEDOWN:  return "PgDn";
    /* F 区 */
    case KC_F1:        return "F1";   case KC_F2:   return "F2";
    case KC_F3:        return "F3";   case KC_F4:   return "F4";
    case KC_F5:        return "F5";   case KC_F6:   return "F6";
    case KC_F7:        return "F7";   case KC_F8:   return "F8";
    case KC_F9:        return "F9";   case KC_F10:  return "F10";
    case KC_F11:       return "F11";  case KC_F12:  return "F12";
    /* 箭头 */
    case KC_UP:        return "Up";
    case KC_DOWN:      return "Down";
    case KC_LEFT:      return "Left";
    case KC_RIGHT:     return "Right";
    default:           return "?";
    }
}

static inline const char *smartkb_key_name(smartkb_key_t key)
{
    if (key.keycode != KC_NO) {
        return keycode_name(key.keycode);
    }

    switch (key.modifier) {
    case MOD_LCTRL:  return "LCtrl";
    case MOD_LSHIFT: return "LShift";
    case MOD_LALT:   return "LAlt";
    case MOD_LGUI:   return "LGUI";
    case MOD_RCTRL:  return "RCtrl";
    case MOD_RSHIFT: return "RShift";
    case MOD_RALT:   return "RAlt";
    case MOD_RGUI:   return "RGUI";
    default:         return "--";
    }
}

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_KEYMAP_H */
