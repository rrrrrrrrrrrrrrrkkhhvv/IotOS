#ifndef KEYBOARD_H
#define KEYBOARD_H
#include <stdint.h>
#include <stdbool.h>

#define KB_QUEUE_SIZE 256

struct key {
    uint8_t code;
    bool is_press;
};

void keyboard_push(uint8_t id, bool is_press);
struct key *keyboard_pop();
bool keyboard_canpop();
uint8_t key_to_vga(uint8_t keycode, bool lshift, bool rshift);

#define KEY_SPACE 0xFF
#define KEY_BACKSPACE 0xFE
#define KEY_RSHIFT 0xFD
#define KEY_LSHIFT 0xFC
#define KEY_RCTRL 0xFB
#define KEY_LCTRL 0xFA
#define KEY_RALT 0xF9
#define KEY_LALT 0xF8

#define KEY_F1 0xE0
#define KEY_F2 0xE1
#define KEY_F3 0xE2
#define KEY_F4 0xE3
#define KEY_F5 0xE4
#define KEY_F6 0xE5
#define KEY_F7 0xE6
#define KEY_F8 0xE7
#define KEY_F9 0xE8
#define KEY_F10 0xE9
#define KEY_F11 0xEA
#define KEY_F12 0xEB
#define KEY_F13 0xEC
#define KEY_F14 0xED
#define KEY_F15 0xEE
#define KEY_F16 0xEF
#define KEY_F17 0xF0
#define KEY_F18 0xF1
#define KEY_F19 0xF2
#define KEY_F20 0xF3
#define KEY_F21 0xF4
#define KEY_F22 0xF5
#define KEY_F23 0xF6
#define KEY_F24 0xF7

#define KEY_ESC 0xDF
#define KEY_SUPER 0xDE
#define KEY_TAB 0xDC
#define KEY_CAPS 0xDB
#define KEY_ENTER 0xDA
#define KEY_PRNTSCR 0xD9
#define KEY_SCRLCK 0xD8
#define KEY_INS 0xD7
#define KEY_DEL 0xD6
#define KEY_HOME 0xD5
#define KEY_END 0xD4
#define KEY_PGUP 0xD3
#define KEY_PGDOWN 0xD2

#define KEY_UP 0xD1
#define KEY_DOWN 0xD0
#define KEY_LEFT 0xCF
#define KEY_RIGHT 0xCE

#define KEY_NUMLOCK 0xCD

#define KEY_ASTERIX 0xCC

#define KEY_NULL 0xCB

#define KEY_0 0
#define KEY_1 1
#define KEY_2 2
#define KEY_3 3
#define KEY_4 4
#define KEY_5 5
#define KEY_6 6
#define KEY_7 7
#define KEY_8 8
#define KEY_9 9

#define KEY_NUM0 10
#define KEY_NUM1 11
#define KEY_NUM2 12
#define KEY_NUM3 13
#define KEY_NUM4 14
#define KEY_NUM5 15
#define KEY_NUM6 16
#define KEY_NUM7 17
#define KEY_NUM8 18
#define KEY_NUM9 19

#define KEY_Q 20
#define KEY_W 21
#define KEY_E 22
#define KEY_R 23
#define KEY_T 24
#define KEY_Y 25
#define KEY_U 26
#define KEY_I 27
#define KEY_O 28
#define KEY_P 29
#define KEY_A 30
#define KEY_S 31
#define KEY_D 32
#define KEY_F 33
#define KEY_G 34
#define KEY_H 35
#define KEY_J 36
#define KEY_K 37
#define KEY_L 38
#define KEY_Z 39
#define KEY_X 40
#define KEY_C 41
#define KEY_V 42
#define KEY_B 43
#define KEY_N 44
#define KEY_M 45

#define KEY_BTICK 50
#define KEY_MINUS 51
#define KEY_PLUS 52
#define KEY_EQUAL 53
#define KEY_SQBRACKET_OPEN 54
#define KEY_SQBRACKET_CLOSE 55
#define KEY_BSLASH 56
#define KEY_SEMICOLON 57
#define KEY_SINGLEQUOTE 58
#define KEY_COMMA 59
#define KEY_PERIOD 60
#define KEY_SLASH 61

#endif