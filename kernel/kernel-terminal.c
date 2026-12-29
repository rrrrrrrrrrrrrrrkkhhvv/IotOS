#include "console.h"
#include "kernel-init.h"
#include "keyboard.h"
#include "kheap.h"
#include <stdint.h>
#include "driver/blockdevice/ata_disk.h"

const char logo[] = 
"╔══════╗\n"
"╚═╗  ╔═╝       ───╥───╔═══════╗ ╔══════╗\n"
"  ║  ║   ┌──────┐ ║   ║ ┌───┐ ║ ║  ════╝\n"
"  ║  ║   │ ┌──┐ │ ║   ║ │   │ ║ ╚╦═════╗\n"
"  ║  ║   │ │  │ │ ║   ║ │   │ ║  ╚═══╗ ║\n"
"╔═╝  ╚═╗ │ └──┘ │     ║ └───┘ ║ ╔════╝ ║\n"
"╚══════╝ └──────┘     ╚═══════╝ ╚══════╝ Alpha 0.1\n"
"\"it does nothing\" - Derb\n"
"why am i even calling it alpha 0.1\n\n";

struct console screen = {0, 0, true, 0x0F};

const char HEX_DIGITS[] = "0123456789ABCDEF";

bool string_startswith(const char *s1, const char *prefix) {
    while ((*prefix) && (*s1 == *prefix)) {
        s1++;
        prefix++;
    }
    return *prefix == 0;
}

void print_block(uint32_t block) {
    uint16_t content[256];
    if (!read_blocks(block, 1, content)) {
        printstring(&screen, "Read failed");
        return;
    }
    for (int i = 0; i < 256; i++) {
        for (int x = 0; x < 4; x++) {
            uint8_t digit = (content[i] >> (x * 4)) & 0xF;
            printchar(&screen, HEX_DIGITS[digit]);
        }
    }
}

void exec_cmd(char *cmd) {
    printchar(&screen, 1);

    if (string_startswith(cmd, "echo")) {
        cmd += 5;
        printstring(&screen, cmd);
    }
    else if (string_startswith(cmd, "help")) {
        const char help_str[] = "help: shows this\necho: echos the arguments to the screen\nread: reads a 512 byte block directly from the ATA driver";
        printstring(&screen, help_str);
    }
    else if (string_startswith(cmd, "read")) {
        uint32_t block = 0;
        for (int i = 0; cmd[i] != 0; i++) {
            if (cmd[i + 5] == '\0') break;
            for (int d = 0; d < 16; d++) {
                if (cmd[i + 5] == HEX_DIGITS[d]) {
                    block = (block << i * 4) | d;
                }
            }
        }
        print_block(block);
    }
    else {
        const char unknown_str[] = "Invalid command";
        printstring(&screen, unknown_str);
    }
    
    printchar(&screen, 1);
    printchar(&screen, '>');
    printchar(&screen, ' ');
}

void kernel_terminal() {
    outb(0x3D4, 0x0A);
    outb(0x3D5, 0x20);
        
    bool lshift = false;
    bool rshift = false;

    while (inb(0x64) & 1) { inb(0x60); }

    printstring(&screen, logo);

    printchar(&screen, '>');
    printchar(&screen, ' ');

    uint16_t buff_size = 16;
    char *cmd = k_alloc_mem(buff_size);
    char *cmd_write = cmd;

    for (;;) {
        __asm__ volatile ("cli");
        if (!keyboard_canpop()) {
            __asm__ volatile ("sti; hlt");
            continue;
        }
        __asm__ volatile ("sti");

        struct key *key = keyboard_pop();
        if (key->code == KEY_LSHIFT) {
            lshift = key->is_press;
        } else if (key->code == KEY_RSHIFT) {
            rshift = key->is_press;
        } else if (key->code == KEY_ENTER && key->is_press) {
            *cmd_write = '\0';
            exec_cmd(cmd);

            k_free_mem(cmd);
            buff_size = 16;
            cmd = k_alloc_mem(buff_size);
            cmd_write = cmd;
        }  
        else if (key->is_press) {
            if (key->code == KEY_BACKSPACE && cmd_write > cmd) {
                cmd_write--;
                back_cursor(&screen);
                continue;
            }
            uint8_t vga_code = key_to_vga(key->code, lshift, rshift);

            if (vga_code) {
                printchar(&screen, vga_code);

                uint32_t len = cmd_write - cmd;
                if (len + 1 >= buff_size) {
                    buff_size *= 2;
                    char *new = k_realloc_mem(cmd, buff_size);
                    if (new) {
                        cmd = new;
                        cmd_write = cmd + len;
                        *cmd_write++ = vga_code;
                    }
                } else {
                    *cmd_write++ = vga_code;
                }
            }
        }
    }
}
