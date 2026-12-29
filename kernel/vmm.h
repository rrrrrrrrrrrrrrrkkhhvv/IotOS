#ifndef VMM_H
#define VMM_H
#include <stdint.h>
#include "pmm.h"

#define HHDM_base 0xFFFF800000000000
#define KERNEL_VMA 0xFFFFFFFF80000000

#define VMM_PRESENT 1
#define VMM_WRITE 2
#define VMM_USER 4
#define VMM_NOCACHE 16
#define VMM_NOEXEC 2048 

static inline void *phys_to_kvirt(uintptr_t addr) {return (void *)(addr + HHDM_base); }
static inline uint64_t kvirt_to_phys(const void *addr) {return (uintptr_t)addr - HHDM_base; }

#define set_bit(number, bit) ((number) | (1ULL << (bit)))
#define clear_bit(number, bit) ((number) & (~(1ULL << (bit))))
#define get_bit(number, bit) ((number) & (1ULL << (bit)))

struct pageTable {
    uint64_t table[512];
} __attribute__((aligned(0x1000)));

struct pagePointer {
    uint64_t *entry;
    uint8_t level;
};

struct tss_struct {
    uint32_t resv_0;
    uintptr_t RSP0;
    uintptr_t RSP1;
    uintptr_t RSP2;
    uint64_t resv_1;
    uintptr_t IST1;
    uintptr_t IST2;
    uintptr_t IST3;
    uintptr_t IST4;
    uintptr_t IST5;
    uintptr_t IST6;
    uintptr_t IST7;
    uint64_t resv_2;
    uint16_t resv_3;
    uint16_t IOPB;

}__attribute__((packed));

extern struct tss_struct *tss;

static inline void set_present(uint64_t *entry) { *entry = set_bit(*entry, 0); }
static inline void clear_present(uint64_t *entry) { *entry = clear_bit(*entry, 0); }
static inline uint64_t get_present(uint64_t entry) { return get_bit(entry, 0); }

static inline void set_rw(uint64_t *entry) { *entry = set_bit(*entry, 1); }
static inline void clear_rw(uint64_t *entry) { *entry = clear_bit(*entry, 1); }
static inline uint64_t get_rw(uint64_t entry) { return get_bit(entry, 1); }

static inline void set_user(uint64_t *entry) { *entry = set_bit(*entry, 2); }
static inline void clear_user(uint64_t *entry) { *entry = clear_bit(*entry, 2); }
static inline uint64_t get_user(uint64_t entry) { return get_bit(entry, 2); }

static inline void set_pwt(uint64_t *entry) { *entry = set_bit(*entry, 3); }
static inline void clear_pwt(uint64_t *entry) { *entry = clear_bit(*entry, 3); }
static inline uint64_t get_pwt(uint64_t entry) { return get_bit(entry, 3); }

static inline void set_page_cache_disable(uint64_t *entry) { *entry = set_bit(*entry, 4); }
static inline void clear_page_cache_disable(uint64_t *entry) { *entry = clear_bit(*entry, 4); }
static inline uint64_t get_page_cache_disable(uint64_t entry) { return get_bit(entry, 4); }

static inline void set_huge_page(uint64_t *entry) { *entry = set_bit(*entry, 7); }
static inline void clear_huge_page(uint64_t *entry) { *entry = clear_bit(*entry, 7); }
static inline uint64_t get_huge_page(uint64_t entry) { return get_bit(entry, 7); }

static inline void set_global(uint64_t *entry) { *entry = set_bit(*entry, 8); }
static inline void clear_global(uint64_t *entry) { *entry = clear_bit(*entry, 8); }
static inline uint64_t get_global(uint64_t entry) { return get_bit(entry, 8); }

static inline uintptr_t get_next(uint64_t entry) { return entry & (0xFFFFFFFFFFULL << 12); }

struct pagePointer find_page(uintptr_t pml4_table_phys, uintptr_t addr);
uintptr_t virt_to_phys(uintptr_t pml4_table_phys, uintptr_t addr);
bool map_addr(struct pmm_info *pmm, uintptr_t pml4_table_phys, uintptr_t virt, uint64_t phys, uint16_t flags);
uintptr_t map_next(struct pmm_info *pmm, uintptr_t pml4_table_phys, uintptr_t virt, uint16_t flags);
static bool map_range(struct pmm_info *pmm, uintptr_t pml4_phys, uintptr_t start, uintptr_t end, uint16_t flags);
bool unmap_addr(struct pmm_info *pmm, uintptr_t pml4_table_phys, uintptr_t addr, uint64_t *phys_out);
uintptr_t make_pml4(struct pmm_info *pmm, struct multiboot_tag_mmap *mem_map);

#endif