#include <stdint.h>
#include <stdbool.h>
#include "console.h"
#include "vmm.h"

const uint8_t WIDTH = 80;
const uint8_t HEIGHT = 25;

void printchar_index_color(uint8_t code, uint16_t index, uint8_t color) {
    if (index >= WIDTH * HEIGHT) {return;}
    uintptr_t at = index * 2;
    at += (uintptr_t)phys_to_kvirt(0xB8000);
    *(volatile uint8_t *)at = code;
    *(volatile uint8_t *)(at + 1) = color;
}

void printchar_at_color(struct console *console, uint8_t code, uint8_t row, uint8_t column, uint8_t color) {
    printchar_index_color(code, column + (row * WIDTH), color);
}

uint8_t getchar_at(uint8_t row, uint8_t column) {
    return column + (row * WIDTH) + (uintptr_t)phys_to_kvirt(0xB8000);
}

void printchar_at(struct console *console, uint8_t code, uint8_t row, uint8_t column) {
    printchar_at_color(console, code, row, column, console->color);
}

void shift_up(struct console *console) {
    for (uint16_t i = 0; i < (WIDTH * (HEIGHT - 1)); i++) {
        uintptr_t from = ((i + WIDTH) * 2) + (uintptr_t)phys_to_kvirt(0xB8000);
        printchar_index_color(*(uint8_t *)(from), i, *(uint8_t *)(from+1));
    }
    for (uint8_t i = 0; i < WIDTH; i++) {
        printchar_at(console, 0x20, HEIGHT - 1, i);
        console->column = 0;
    }
}

void advance_cursor(struct console *console) {
    console->column = (console->column + 1) % WIDTH;
    if (console->column == 0) {
        if (console->row == HEIGHT - 1) {
            shift_up(console);
        } else {
            console->row += 1;
        }
    }
}

void back_cursor(struct console *console) {
    int16_t newcol = (console->column - 1);
    if (console->cursor) printchar_at_color(console, 0, console->row, console->column, console->color);
    if (newcol < 0) {
        if (console->row - 1 < 0) {
            if (console->cursor) printchar_at_color(console, 0xB0, console->row, console->column, 0b10001111);
            return;
        }
        console->row -= 1;
        console->column = WIDTH - 1;
    } else {
        console->column = newcol;
    }
    if (console->cursor) printchar_at_color(console, 0xB0, console->row, console->column, 0b10001111);
}

void advance_cursor_row(struct console *console) {
    if (console->cursor) printchar_at(console, 0, console->row, console->column);
    if (console->row == HEIGHT - 1) shift_up(console);
    else console->row += 1;
    console->column = 0;
    if (console->cursor) printchar_at_color(console, 0xB0, console->row, console->column, 0b10001111);
}

void printchar(struct console *console, uint8_t code) {
    if (code == 0) return;
    if (code == 1) advance_cursor_row(console);
    else if (code == 0xFF) back_cursor(console);
    else {
        printchar_at(console, code, console->row, console->column);
        advance_cursor(console);
        if (console->cursor) {
            printchar_at_color(console, 0xB0, console->row, console->column, 0b10001111);
        }
    }
}

void printstring(struct console *console, const char *string) {
    for (int i = 0; string[i] != '\0'; i++) {
        printchar(console, string[i] == '\n' ? 1 : string[i]);
    }
}