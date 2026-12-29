#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "vmm.h"
#include "kernel-init.h"
#include "pmm.h"

extern char text_start[];
extern char text_end[];

extern char rodata_start[];
extern char rodata_end[];

extern char data_start[];
extern char data_end[];

extern char bss_start[];
extern char bss_end[];

struct tss_struct *tss = NULL;

static void clear_next(uint64_t *entry) {
    *entry &= ~(0xFFFFFFFFFFULL << 12);
}
static void set_next(uint64_t *entry, uintptr_t addr) {
    clear_next(entry);
    *entry |= (addr & (0xFFFFFFFFFFULL << 12));
}

struct pageTable *next_table(uint64_t entry) {
    return (struct pageTable *)phys_to_kvirt(get_next(entry));
}

static inline void invlpg(uintptr_t addr) {
    asm volatile ("invlpg (%0)" :: "r"(addr) : "memory");
}

void set_no_exec(uint64_t *entry) { *entry = set_bit(*entry, 63); }
void clear_no_exec(uint64_t *entry) { *entry = clear_bit(*entry, 63); }
uint64_t get_no_exec(uint64_t entry) { return get_bit(entry, 63); }

struct pagePointer find_page(uintptr_t pml4_table_phys, uintptr_t addr) {
    struct pageTable *table = (struct pageTable *)phys_to_kvirt(pml4_table_phys);
    for (int l = 4; l >= 1; l--) {
        uint64_t *entry = &table->table[(addr >> (12 + 9 * (l - 1))) & 0x1FF];
        if (!get_present(*entry) || l == 1 || (l != 4 && get_huge_page(*entry))) {
            return (struct pagePointer){entry, l};
        }
        table = next_table(*entry);
    }
    return (struct pagePointer){0, 0};
}

uint64_t virt_to_phys(uintptr_t pml4_table_phys, uintptr_t addr) {
    struct pageTable *table = (struct pageTable *)phys_to_kvirt(pml4_table_phys);
    for (int l = 4; l >= 1; l--) {
        uint64_t *entry = &table->table[(addr >> (12 + 9 * (l - 1))) & 0x1FF];
        if (!get_present(*entry)) {
            return ~0ULL;
        }
        if (l == 1 || (l != 4 && get_huge_page(*entry))) {
            uint64_t size = 1ULL << (12 + 9 * (l - 1));
            return (get_next(*entry) & ~(size - 1)) | (addr & (size - 1));
        }
        table = next_table(*entry);
    }
    return ~0ULL;
}

bool map_addr(struct pmm_info *pmm, uintptr_t pml4_table_phys, uintptr_t virt, uint64_t phys, uint16_t flags) {
    if ((virt | phys) & 0xFFF) return false;
    struct pageTable *table = (struct pageTable *)phys_to_kvirt(pml4_table_phys);
    for (int l = 4; l >= 1; l--) {
        uint64_t *entry = &table->table[(virt >> (12 + 9 * (l - 1))) & 0x1FF];
        if (!get_present(*entry) && l > 1) {
            uintptr_t table_addr = (uint64_t)reserve_mem(pmm) * 4096;
            if (table_addr == 0) return false;
            struct pageTable *new_table = (struct pageTable *)phys_to_kvirt(table_addr);
            for (int i = 0; i < 512; i++) new_table->table[i] = 0ULL;
            *entry = 0;
            set_next(entry, table_addr);
            set_rw(entry);
            set_present(entry);
            *entry |= (flags & 0x4);
        }
        if (l == 1 && get_present(*entry)) return false;
        if (l > 1 && get_present(*entry) && get_huge_page(*entry)) return false;
        if (l == 1) {
            *entry = 0;
            set_next(entry, phys);
            *entry |= (flags & 0b11111111111) | ((uint64_t)((flags >> 11) & 0b1) << 0x3F) | 1;
            clear_huge_page(entry);
            return true;
        }
        table = next_table(*entry);
    }
    return false;
}

uintptr_t map_next(struct pmm_info *pmm, uintptr_t pml4_table_phys, uintptr_t virt, uint16_t flags) {
    uint64_t phys = reserve_mem(pmm) * 4096;
    return map_addr(pmm, pml4_table_phys, virt, phys, flags) ? phys : 0;
}

bool clear_table_if_empty(struct pmm_info *pmm, struct pageTable *parent_table, uint16_t index) {
    struct pageTable *table = (struct pageTable *)get_next(parent_table->table[index]);
    for (int i = 0; i < 512; i++) {
        if (get_present(table->table[i])) return false;
    }
    free_mem(pmm, (uintptr_t)table/4096);
    clear_present(&parent_table->table[index]);
    return true;
}

static bool table_empty(struct pageTable *table) {
    for (int i = 0; i < 512; i++) {
        if (get_present(table->table[i])) return false;
    }
    return true;
}

bool unmap_addr(struct pmm_info *pmm, uintptr_t pml4_table_phys, uintptr_t addr, uint64_t *phys_out) {
    struct pageTable *tables[5];
    uint16_t indexes[5];
    tables[4] = (struct pageTable *)phys_to_kvirt(pml4_table_phys);
    for (int l = 4; l >= 1; l--) {
        indexes[l] = (addr >> (12 + 9 * (l - 1))) & 0x1FF;
        uint64_t *entry = &tables[l]->table[indexes[l]];
        if (!get_present(*entry)) return false;
        if (l > 1 && get_huge_page(*entry)) return false;
        if (l == 1) {
            *phys_out = get_next(*entry);
            *entry = 0;
            invlpg(addr);
            for (int up = 1; up < 4; up++) {
                if (!table_empty(tables[up])) break;
                free_mem(pmm, kvirt_to_phys(tables[up]) / 4096);
                tables[up + 1]->table[indexes[up + 1]] = 0;
            }
            return true;
        }
        tables[l - 1] = next_table(*entry);
    }
    return false;
}

static bool map_range(struct pmm_info *pmm, uintptr_t pml4_phys, uintptr_t start, uintptr_t end, uint16_t flags) {
    start &= ~0xFFFULL;
    end = (end + 4095) & ~0xFFFULL;
    for (uintptr_t virt = start; virt < end; virt += 4096) {
        if (!map_addr(pmm, pml4_phys, virt, virt - KERNEL_VMA, flags)) return false;
    }
    return true;
}

extern char k_phys_start[];

static bool map_region(struct pmm_info *pmm, uintptr_t pml4_phys, uintptr_t virt_start, uintptr_t virt_end, uint64_t phys_start, uint16_t flags) {
    virt_start &= ~0xFFFULL;
    phys_start &= ~0xFFFULL;
    virt_end = (virt_end + 4095) & ~0xFFFULL;
    for (uintptr_t off = 0; virt_start + off < virt_end; off += 4096) {
        if (!map_addr(pmm, pml4_phys, virt_start + off, phys_start + off, flags)) return false;
    }
    return true;
}

static bool map_kernel_section(struct pmm_info *pmm, uintptr_t pml4_phys, char *start, char *end, uint16_t flags) {
    return map_region(pmm, pml4_phys, (uintptr_t)start, (uintptr_t)end, (uintptr_t)start - KERNEL_VMA, flags); 
}

struct tss_struct *make_tss(struct pmm_info *pmm) {
    struct tss_struct *tss = (struct tss_struct *)(phys_to_kvirt((uintptr_t)reserve_mem(pmm) * 4096));
    if ((uintptr_t)tss == 0) panic("no page available for TSS", "KERNEL/TSS");
    uintptr_t ist1 = ((uintptr_t)reserve_mem(pmm) * 4096) + 4096;
    tss->IST1 = ist1;
    tss->IOPB = sizeof(struct tss_struct);
    return tss;
}

void load_gdt(struct pmm_info *pmm) {
    static uint64_t gdt[7] = {0, 0x00209A0000000000ULL, 0x0000920000000000ULL, 0x0000F20000000000, 0x0020FA0000000000, 0};
    tss = make_tss(pmm);
    gdt[5] = ((sizeof(struct tss_struct) - 1) & 0xFFFFULL) | (((uintptr_t)tss & 0xFFFFFFULL) << 16) | (0x89ULL << 40) | ((((sizeof(struct tss_struct) - 1) >> 16) & 0xFULL) << 48) | (0x0ULL << 52) | ((((uintptr_t)tss >> 24) & 0xFFULL) << 56);

    gdt[6] = ((uintptr_t)tss >> 32) & 0xFFFFFFFFULL;
    struct { uint16_t limit; uint64_t base; } __attribute__((packed))
        gdtr = { sizeof(gdt) - 1, (uint64_t)gdt };

    __asm__ volatile ("lgdt %0;" : : "m"(gdtr) : "memory");
    __asm__ volatile ("ltr %0;" : : "r"((uint16_t)0x28) : "memory");
    __asm__ volatile (
        "mov $0x10, %%ax;"
        "mov %%ax, %%ds;"
        "mov %%ax, %%es;"
        "mov %%ax, %%fs;"
        "mov %%ax, %%gs;"
        "mov %%ax, %%ss;"
        "pushq $0x08;"
        "lea 1f(%%rip), %%rax;"
        "pushq %%rax;"
        "lretq;"
        "1:"
        : : : "rax", "memory");
}

uintptr_t make_pml4(struct pmm_info *pmm, struct multiboot_tag_mmap *mem_map) {
    uint64_t frame = reserve_mem(pmm) * 4096ULL;
    if (frame == 0) panic("Out of memory while building page tables (bro is too broke for ram :skull:)", "KERNEL/VMM");
    uintptr_t pml4_phys = frame;
    struct pageTable *pml4_table = (struct pageTable *)phys_to_kvirt(pml4_phys);
    for (int i = 0; i < 512; i++) {
        pml4_table->table[i] = 0;
    }

    uint64_t max_mem = 0;
    uintptr_t p = (uintptr_t)mem_map + 16;
    uintptr_t end = (uintptr_t)mem_map + mem_map->size;
    for (; p < end; p += mem_map->entry_size) {
        struct multiboot_mmap_entry *entry = (struct multiboot_mmap_entry *)p;
        if (entry->type != 1 && entry->type != 3) continue;
        if (entry->addr + entry->len > max_mem) max_mem = entry->addr + entry->len;
    }
    if (max_mem > KERNEL_VMA - HHDM_base) panic("System has too much RAM (in this economy HOW)", "KERNEL/VMM");

    uint16_t rw_nx = VMM_PRESENT | VMM_WRITE | VMM_NOEXEC;
    bool ok = true;

    ok = ok && map_kernel_section(pmm, pml4_phys, text_start, text_end, VMM_PRESENT);
    ok = ok && map_kernel_section(pmm, pml4_phys, rodata_start, rodata_end, VMM_PRESENT | VMM_NOEXEC);
    ok = ok && map_kernel_section(pmm, pml4_phys, data_start, data_end, rw_nx);
    ok = ok && map_kernel_section(pmm, pml4_phys, bss_start, bss_end, rw_nx);

    ok = ok && map_region(pmm, pml4_phys, HHDM_base, HHDM_base + max_mem, 0, rw_nx);

    if (!ok) panic("Failed to build kernel page tables", "KERNEL:VMM");

    uintptr_t rsp;
    __asm__ volatile ("mov %%rsp, %0" : "=r"(rsp));
    if (!virt_to_phys(pml4_phys, (uintptr_t)make_pml4) ||
        !virt_to_phys(pml4_phys, rsp) ||
        !virt_to_phys(pml4_phys, HHDM_base + frame) ||
        !virt_to_phys(pml4_phys, HHDM_base + 0xB8000)) {
        panic("New page tables are missing a required mapping", "KERNEL/VMM");
    }

    load_gdt(pmm);

    return pml4_phys;
}