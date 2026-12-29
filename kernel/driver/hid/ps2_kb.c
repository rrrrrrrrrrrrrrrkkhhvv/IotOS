#include <stdbool.h>
#include <stdint.h>
#include "../../kernel-init.h"
#include "../../keyboard.h"

#define RELEASE 0x80
static const uint8_t map[0x59] = {
    KEY_NULL, KEY_ESC, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9, KEY_0, KEY_MINUS, KEY_EQUAL, KEY_BACKSPACE,
    KEY_TAB, KEY_Q, KEY_W, KEY_E, KEY_R, KEY_T, KEY_Y, KEY_U, KEY_I, KEY_O, KEY_P, KEY_SQBRACKET_OPEN, KEY_SQBRACKET_CLOSE,
    KEY_ENTER, KEY_LCTRL, KEY_A, KEY_S, KEY_D, KEY_F, KEY_G, KEY_H, KEY_J, KEY_K, KEY_L, KEY_SEMICOLON, KEY_SINGLEQUOTE, KEY_BTICK,
    KEY_LSHIFT, KEY_BSLASH, KEY_Z, KEY_X, KEY_C, KEY_V, KEY_B, KEY_N, KEY_M, KEY_COMMA, KEY_PERIOD, KEY_SLASH, KEY_RSHIFT, KEY_ASTERIX,
    KEY_LALT, KEY_SPACE, KEY_CAPS,
    KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8, KEY_F9, KEY_F10,
    KEY_NUMLOCK, KEY_SCRLCK, KEY_NUM7, KEY_NUM8, KEY_NUM9, KEY_MINUS, KEY_NUM4, KEY_NUM5, KEY_NUM6, KEY_PLUS, KEY_NUM1, KEY_NUM2, KEY_NUM3, KEY_NUM0, KEY_PERIOD,
    KEY_NULL, KEY_NULL, KEY_NULL,
    KEY_F11, KEY_F12,
};

static bool special = false;

uint8_t read_kb() {
    while (!(inb(0x64) & 1)) {}
    return inb(0x60);
}

void on_keyboard_int() {
    uint8_t key = inb(0x60);
    if (key == 0xE0) { special = true; return; }
    if (special) { special = false; return; }
    uint8_t code = key & 0x7F; 
    bool pressed = !(key & RELEASE);
    if (code < sizeof(map)) {
        if (map[code] == KEY_NULL) return;
        keyboard_push(map[code], pressed);
    }
}