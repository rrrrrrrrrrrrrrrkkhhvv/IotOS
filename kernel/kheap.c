#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "pmm.h"
#include "vmm.h"
#include "kernel-init.h"
#include "kheap.h"
#include "thread-man.h"

extern char k_end[];

extern char heap_start[];

static uintptr_t HEAP_START = 0;
static uintptr_t heap_end = 0;
static struct kheap_segment *first_segment;
struct pmm_info *pmm;
uintptr_t main_pml4;

void init_kheap(struct pmm_info *pmm_ptr, uintptr_t pml4_phys) {
    pmm = pmm_ptr;
    main_pml4 = pml4_phys;
    HEAP_START = (uintptr_t)heap_start;
    heap_end = HEAP_START + 4096;
    uintptr_t heap_phys_start = reserve_mem(pmm) * 4096;
    map_addr(pmm, main_pml4, HEAP_START, heap_phys_start, VMM_PRESENT | VMM_WRITE);
    first_segment = (struct kheap_segment *)HEAP_START;
    first_segment->used = false;
    first_segment->len = HEAP_SIZE - sizeof(struct kheap_segment);
    first_segment->next = NULL;
}

void *k_alloc_mem(uint32_t bytes) {
    uint32_t alloc_bytes = roundupuint32(bytes, 16);
    if (alloc_bytes < 16) return NULL;
    if (alloc_bytes > HEAP_SIZE) return NULL;

    struct kheap_segment *next_segment = first_segment;
    while (next_segment != NULL) {
        uint64_t int_flags = disable_int();
        if (!next_segment->used && next_segment->len >= alloc_bytes) {
            if (next_segment->next == NULL) {
                uintptr_t new_end = (uintptr_t)next_segment + sizeof(struct kheap_segment) + alloc_bytes + sizeof(struct kheap_segment);
                while (heap_end < new_end) {
                    uintptr_t new_page = reserve_mem(pmm) * 4096;
                    if (new_page == 0) { enable_int(int_flags); return NULL; }
                    map_addr(pmm, main_pml4, heap_end, new_page, VMM_PRESENT | VMM_WRITE);
                    heap_end += 4096;
                }
            }
            if (next_segment->len >= alloc_bytes + sizeof(struct kheap_segment) + 16) {
                next_segment->used = true;
                uint32_t new_len = next_segment->len - alloc_bytes - sizeof(struct kheap_segment);
                next_segment->len = alloc_bytes;
                struct kheap_segment *new_segment = (struct kheap_segment *)((uintptr_t)next_segment + next_segment->len + sizeof(struct kheap_segment));
                new_segment->used = false;
                new_segment->len = new_len;
                new_segment->next = next_segment->next;
                next_segment->next = new_segment;
                enable_int(int_flags);
                return (void *)((uintptr_t)next_segment + sizeof(struct kheap_segment));
            }
            next_segment->used = true;
            enable_int(int_flags);
            return (void *)((uintptr_t)next_segment + sizeof(struct kheap_segment));
        }
        next_segment = next_segment->next;
    }
    return NULL;
}

void *k_realloc_mem(void *old, uint32_t new_size) {
    uint32_t size = roundupuint32(new_size, 16);
    struct kheap_segment *next_segment = first_segment;
    bool found_target = false;

    uint64_t int_flags = disable_int();
    while (next_segment != NULL) {
        if ((uintptr_t)next_segment + sizeof(struct kheap_segment) == (uintptr_t)old) {
            if (size <= next_segment->len) { enable_int(int_flags); return old; }
            if (next_segment->next == NULL) { enable_int(int_flags); return old; }
            
            if (!next_segment->next->used && next_segment->next->len >= size - next_segment->len) {
                if (next_segment->next->next == NULL) {
                    uintptr_t new_end = (uintptr_t)next_segment + sizeof(struct kheap_segment) + size + sizeof(struct kheap_segment);
                    while (heap_end < new_end) {
                        uintptr_t new_page = reserve_mem(pmm) * 4096;
                        if (new_page == 0) { enable_int(int_flags); return NULL; }
                        map_addr(pmm, main_pml4, heap_end, new_page, VMM_PRESENT | VMM_WRITE);
                        heap_end += 4096;
                    }
                }
                if (next_segment->next->len - (size - next_segment->len) > 0) {
                    struct kheap_segment *new_next = (struct kheap_segment *)((uintptr_t)old + size);
                    new_next->len = next_segment->next->len - (size - next_segment->len);
                    new_next->used = false;
                    new_next->next = next_segment->next->next;
                    next_segment->next = new_next;
                    next_segment->len = size;
                }
                else {
                    next_segment->next = next_segment->next->next;
                    next_segment->len += next_segment->next->len + sizeof(struct kheap_segment);
                }

                enable_int(int_flags);
                return old;
            }
            found_target = true;
            break;
        }
        next_segment = next_segment->next;
    }
    enable_int(int_flags);

    if (found_target) {
        void *new = k_alloc_mem(size);
        if (new == 0) return NULL;
        for (int i = 0; i < ((struct kheap_segment *)((uintptr_t)old - sizeof(struct kheap_segment)))->len; i++) {
            *(uint8_t *)((uintptr_t)new + i) = *(uint8_t *)((uintptr_t)old + i);
        }
        k_free_mem(old);
        return new;
    }
    return NULL;
} 

void k_free_mem(void *ptr) {
    uintptr_t addr = (uintptr_t)addr;
    if (addr < HEAP_START || addr > heap_end) return;
    struct kheap_segment *prev_segment = NULL;
    struct kheap_segment *this_segment = first_segment;
    while (this_segment != NULL) {
        uint64_t int_flags = disable_int();
        if ((uintptr_t)this_segment + sizeof(struct kheap_segment) == addr) {
            if (!this_segment->used) { enable_int(int_flags); return; }
            struct kheap_segment *next_segment = this_segment->next;
            this_segment->used = false;

            if (next_segment != NULL && !next_segment->used) {
                this_segment->len += next_segment->len + sizeof(struct kheap_segment);
                this_segment->next = next_segment->next;
            }
            if (prev_segment != NULL && !prev_segment->used) {
                prev_segment->len += this_segment->len + sizeof(struct kheap_segment);
                prev_segment->next = this_segment->next;
            }
            enable_int(int_flags);
            return;
        }
        enable_int(int_flags);
        prev_segment = this_segment;
        this_segment = this_segment->next;
    }
}