#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "pmm.h"
#include "kernel-init.h"
#include "vmm.h"

extern char k_phys_start[];
extern char k_phys_end[];

struct pmm_info *make_pmm(struct multiboot_tag_mmap *mmap, uintptr_t mbinfo) {
    uintptr_t kernel_start = (uintptr_t)k_phys_start;
    uintptr_t kernel_end = (uintptr_t)k_phys_end;
    uint64_t max_addr = 0;
    uintptr_t base = UINTPTR_MAX;
    uint16_t useable_entrys_index = 0;
    uint32_t mblen = *(uint32_t *)mbinfo;

    struct multiboot_mmap_entry *useable_entrys[(mmap->size - 16) / mmap->entry_size];

    for (int i = 16; i < mmap->size; i += mmap->entry_size) {
        struct multiboot_mmap_entry* entry = (struct multiboot_mmap_entry *)((uintptr_t)mmap + i);
        if (entry->type == 1) {
            if (entry->addr >= 0x100000000ULL) { continue; }
            if (entry->addr + entry->len > 0x100000000ULL) {
                entry->len = 0x100000000ULL - entry->addr;
            }
            uint64_t min_frames = entry->addr + entry->len;
            if (min_frames > max_addr) {
                max_addr = min_frames;
            }
            if (entry->addr < base) {
                base = entry->addr;
            }
            useable_entrys[useable_entrys_index++] = entry;
        }
    }

    if (base == UINTPTR_MAX) {
        return NULL;
    }

    base = rounddownuint64(base, 4096);

    uint64_t frames = (max_addr - base) / 4096;
    uintptr_t map_addr = 0;

    uint64_t min_addr = kernel_end < mbinfo + mblen ? mbinfo + mblen : kernel_end;

    for (int i = 0; i < useable_entrys_index; i++) {
        struct multiboot_mmap_entry* entry = useable_entrys[i];
        
        uint64_t start = entry->addr > min_addr ? entry->addr : min_addr;
        start = roundupuint64(start, 4096);
        uint64_t end = rounddownuint64(entry->addr + entry->len, 4096);

        if (end > start && end - start >= (frames + 7) / 8 + sizeof(struct pmm_info)) {
            map_addr = start;
            break;
        }
    }

    if (map_addr == 0) {
        return NULL;
    }

    struct pmm_info *info = (struct pmm_info *)map_addr;
    info->mem_base = base;
    info->frames = frames;

    for (int i = 0; i < (frames + 7) / 8; i++) {
        info->map[i] = 0;
    }

    uint32_t kernel_end_page = (kernel_end + 4095) / 4096;
    uint32_t kernel_start_page = kernel_start / 4096;
    uint32_t pmm_end_page = (((sizeof(struct pmm_info) + (frames + 7) / 8) + map_addr) + 4095) / 4096;
    uint32_t pmm_start_page = map_addr / 4096;
    uint32_t mbinfo_start_page = mbinfo / 4096;
    uint32_t mbinfo_end_page = ((mbinfo + mblen)+ 4095) / 4096;
    uint32_t base_page = rounddownuint64(base, 4096) / 4096;

    for (int i = 0; i < useable_entrys_index; i++) {
        struct multiboot_mmap_entry* entry = useable_entrys[i];
        uint64_t min_page = roundupuint64(entry->addr, 4096) / 4096;
        uint64_t max_page = rounddownuint64(entry->addr + entry->len, 4096) / 4096;

        for (uint64_t p = min_page; p < max_page; p++) {
            uint64_t real_p = p - base_page;
            uint64_t part = real_p / 8;
            uint8_t page = real_p % 8;
            if (!((p >= kernel_start_page && p < kernel_end_page) || (p >= pmm_start_page && p < pmm_end_page) || (p >= mbinfo_start_page && p < mbinfo_end_page) || p < 256)) {
                info->map[part] = info->map[part] | (1 << page);
            }
        }
    }

    return (struct pmm_info *)phys_to_kvirt((uintptr_t)info);
}

uint32_t reserve_mem(struct pmm_info *pmm) { // returns page (*4096 to get addr)
    uint64_t bytes = (pmm->frames + 7) / 8;
    for (uint32_t i = 0; i < bytes; i++) {
        if (pmm->map[i] != 0) {
            uint8_t part = 0;
            if (pmm->map[i] & 0b00000001) {part = 0;}
            else if (pmm->map[i] & 0b00000010) {part = 1;}
            else if (pmm->map[i] & 0b00000100) {part = 2;}
            else if (pmm->map[i] & 0b00001000) {part = 3;}
            else if (pmm->map[i] & 0b00010000) {part = 4;}
            else if (pmm->map[i] & 0b00100000) {part = 5;}
            else if (pmm->map[i] & 0b01000000) {part = 6;}
            else if (pmm->map[i] & 0b10000000) {part = 7;}
            pmm->map[i] ^= 1 << part;
            return (i*8) + part + (uint32_t)(pmm->mem_base / 4096);
        }
    }
    return 0;
}

void free_mem(struct pmm_info *pmm, uint32_t page) {
    uint32_t base_page = (uint32_t)(pmm->mem_base / 4096);
    if (page < base_page) { return; }
    page -= base_page;
    if (page >= pmm->frames) { return; }
    pmm->map[page / 8] |= 1 << (page % 8);
}