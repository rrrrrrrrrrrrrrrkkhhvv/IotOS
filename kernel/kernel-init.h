#ifndef KINIT_H
#define KINIT_H

#include <stdint.h>

struct multiboot_mem_info {
    uint32_t type;
    uint32_t size;
    uint32_t mem_low;
    uint32_t mem_high;
};

struct multiboot_mmap_entry {
    uint64_t addr;
    uint64_t len;
    uint32_t type;
    uint32_t zero;
};

struct multiboot_tag_mmap {
    uint32_t type;
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;
    struct multiboot_mmap_entry entries[];
};

void outb(uint16_t port, uint8_t value);
uint8_t inb(uint16_t port);
void send_uart(uint8_t value);
void send_uart_string(const char* string);
void send_uart_hex_32(uint32_t hex);
void send_uart_hex_64(uint64_t hex);

void panic(const char message[], const char module[]);

uint64_t roundupuint64(uint64_t number, uint64_t multiple);
uint64_t rounddownuint64(uint64_t number, uint64_t multiple);
uint32_t roundupuint32(uint32_t number, uint32_t multiple);
uint32_t rounddownuint32(uint32_t number, uint32_t multiple);

#endif