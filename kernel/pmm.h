#ifndef PMM_H
#define PMM_H

#include <stdint.h>
#include "kernel-init.h"

struct pmm_info {
    uint64_t frames;
    uint64_t mem_base;
    uint8_t map[]; // 1 = free, 0 = used
};

struct pmm_info *make_pmm(struct multiboot_tag_mmap *mmap, uintptr_t mbinfo);
void free_mem(struct pmm_info *pmm, uint32_t page);
uint32_t reserve_mem(struct pmm_info *pmm);

#endif
