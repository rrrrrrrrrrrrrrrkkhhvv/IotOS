#ifndef CONSOLE_H
#define CONSOLE_H
#include <stdint.h>
#include <stdbool.h>

struct console {
    uint8_t row;
    uint8_t column;
    bool cursor;
    uint8_t color;
};

void printchar_index_color(uint8_t code, uint16_t index, uint8_t color);
void printchar_at_color(struct console *console, uint8_t code, uint8_t row, uint8_t column, uint8_t color);
void printchar_at(struct console *console, uint8_t code, uint8_t row, uint8_t column);
void shift_up(struct console *console);
void advance_cursor(struct console *console);
void printchar(struct console *console, uint8_t code);
void printstring(struct console *console, const char *string);
void back_cursor(struct console *console);

#endif