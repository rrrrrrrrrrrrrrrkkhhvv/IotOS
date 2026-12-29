#ifndef KHEAP_H
#define KHEAP_H
#include <stdbool.h>
#include <stdint.h>

#define HEAP_SIZE (4096 * 512)

extern struct pmm_info *pmm;
extern uintptr_t main_pml4;

struct kheap_segment {
    bool used;
    uint32_t len;
    struct kheap_segment *next;
};

void init_kheap(struct pmm_info *pmm, uintptr_t pml4_phys);
void *k_alloc_mem(uint32_t bytes);
void k_free_mem(void *ptr);
void *k_realloc_mem(void *old, uint32_t new_size);

#endif