#include <stdbool.h>
#include <stdint.h>
#include <stdint.h>
#include <stddef.h>
#include "kernel-init.h"
#include "kernel-terminal.h"
#include "pmm.h"
#include "vmm.h"
#include "idt.h"
#include "kheap.h"
#include "thread-man.h"
#include "driver/blockdevice/ata_disk.h"
#include "driver/filesystem/fat.h"

extern volatile uint64_t clock_counter;
extern volatile void *panic_loop();
extern char heap_start[];

static uint16_t thread_test_killed = 0;
static uintptr_t pml4 = 0;

const uint16_t UART = 0x3F8;
const char LOADING_STR[] = "\nIotos Loading\n";

void outb(uint16_t port, uint8_t value) {
    asm volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

uint8_t inb(uint16_t port) {
    uint8_t result;
    asm volatile ("inb %1, %0" : "=a"(result) : "Nd"(port));
    return result;
}

void send_uart(uint8_t value) {
    uint8_t status = 0x00;
    while (!(status & 0b00100000)) { status = inb(UART+5); }
    outb(UART, value);
}

void send_uart_string(const char* string) {
    for (uint16_t i = 0; string[i]; i++) {
        char character = string[i];
        if (character == '\n' && (i == 0 || string[i-1] != '\r')) { send_uart('\r'); }
        send_uart(character);
    }
}

void send_uart_hex_32(uint32_t hex) {
    const char HEX_DIGITS[] = "0123456789ABCDEF";
    char output[] = "0x         ";
    for (uint8_t i = 0; i < 8; i++) {
        output[i + 2] = HEX_DIGITS[(hex >> (28 - 4 * i)) & 0xF];
    }
    send_uart_string(output);
}

void send_uart_hex_64(uint64_t hex) {
    const char HEX_DIGITS[] = "0123456789ABCDEF";
    char output[] = "0x                 ";
    for (uint8_t i = 0; i < 16; i++) {
        output[i + 2] = HEX_DIGITS[(hex >> (60 - 4 * i)) & 0xF];
    }
    send_uart_string(output);
}

uint32_t rounddownuint32(uint32_t number, uint32_t multiple) {
    if (number == 0 || multiple == 0) {return 0;}
    return number - (number % multiple);
}

uint32_t roundupuint32(uint32_t number, uint32_t multiple) {
    if (number == 0 || multiple == 0) {return 0;}
    uint32_t down = rounddownuint32(number, multiple);
    if (down == number) { return number;}
    return down + multiple;
}

uint64_t rounddownuint64(uint64_t number, uint64_t multiple) {
    if (number == 0 || multiple == 0) {return 0;}
    return number - (number % multiple);
}

uint64_t roundupuint64(uint64_t number, uint64_t multiple) {
    if (number == 0 || multiple == 0) {return 0;}
    uint64_t down = rounddownuint64(number, multiple);
    if (down == number) { return number;}
    return down + multiple;
}

void thread_test_1() {
    send_uart_string("\n2");
    return;
}

void thread_test_2() {
    send_uart_string("\n3");
    return;
}

void thread_test_3() {
    send_uart_string("\nHi");
    thread_test_killed += 1;
    return;
}

void panic(const char message[], const char module[]) {
    send_uart_string("\n\n\n["); send_uart_string(module); send_uart_string(":PANIK] ");
    send_uart_string(message);
    panic_loop();
}

void kmain(uint32_t info, uint32_t magic) {
    if (magic != 0x36D76289) {
        send_uart_string("[KERNEL:ERR:FATAL] magic does not match Multiboot2\n");
        return;
    }
    send_uart_string("[KERNEL:INFO] magic: ");
    send_uart_hex_32(magic);
    send_uart_string(" \n[KERNEL:INFO] info ptr: ");
    send_uart_hex_32(info);
    
    send_uart_string(LOADING_STR);

    send_uart_string("\n[KERNEL/IDT:INFO] Initializing\n");
    init_idt();
    send_uart_string("[KERNEL/IDT:INFO] IDT initialized\n");

    uintptr_t info_ptr = info;
    uint32_t mb_total_size = *(uint32_t *)info_ptr;
    uintptr_t next_mb_tag = info + 8;
    
    uint8_t parse_mb = 1;

    struct multiboot_tag_mmap *mmap = 0;
    struct multiboot_mem_info *mem_info = 0;

    while (parse_mb) {
        if (next_mb_tag > info + mb_total_size) {
            send_uart_string("[KERNEL/MULTIBOOT:ERR:FATAL] Didn't find end tag");
            return;
        }
        uint32_t type = *(uint32_t *)next_mb_tag;
        uint32_t size = *(uint32_t *)(next_mb_tag + 4);

        if (size < 8) {
            send_uart_string("[KERNEL/MULTIBOOT:ERR:FATAL] Tag size too small");
            return;
        }

        send_uart_string("\n\n[KERNEL/MULTIBOOT:INFO]Multiboot tag:\n  type:");
        send_uart_hex_32(type);
        send_uart_string("\n  size:");
        send_uart_hex_32(size);

        if (type == 4) {
            mem_info = (struct multiboot_mem_info *)next_mb_tag;
            send_uart_string("\n[KERNEL/MULTIBOOT:INFO] Memory Info:\n  Total Memory (kb): ");
            send_uart_hex_32(mem_info->mem_high + mem_info->mem_low);
            send_uart_string("\n Memory start addr: ");
            send_uart_hex_32(mem_info->mem_low << 10);
            send_uart_string("\n  Memory end addr: ");
            send_uart_hex_32((mem_info->mem_high << 10) + (mem_info->mem_low << 10) + 0x00100000);
        }

        if (type == 6) {
            mmap = (struct multiboot_tag_mmap *)next_mb_tag;
            send_uart_string("\n[KERNEL/MULTIBOOT:INFO] Memory Map Info:\n");
            if (mmap->entry_version != 0) { send_uart_string("[KERNERL/MULTIBOOT:WARN] the memory map tag is using a version that might not be supported"); }
            for (int i = 16; i < mmap->size; i += mmap->entry_size) {
                struct multiboot_mmap_entry* entry = (struct multiboot_mmap_entry *)((uintptr_t)mmap + i);
                send_uart_string("  [KERNEL/MULTIBOOT:INFO] Memory Map Entry:\n    Base addr: ");
                send_uart_hex_32(entry->addr);
                send_uart_string("\n    Size: ");
                send_uart_hex_32(entry->len);
                send_uart_string("\n    Type (1 is usable): ");
                send_uart_hex_32(entry->type);
                send_uart_string("\n\n");
            }
        }

        if (type == 0 && size == 8) {
            parse_mb = 0;
        }

        next_mb_tag = next_mb_tag + roundupuint32(size, 8);
    }

    send_uart_string("\n[KERNEL/EGG:INFO] This was a triumph\n");
    send_uart_string("[KERNEL/EGG:INFO] I'm making a note here, HUGE SUCCESS\n");
    send_uart_string("[KERNEL/EGG:INFO] (lol)\n\n");

    send_uart_string("[KERNEL/PMM:INFO] Starting PMM\n");
    struct pmm_info* pmm = make_pmm(mmap, info);

    send_uart_string("[KERNEL/PMM:INFO] Running PMM test\n");

    uint32_t pmm_test_1 = reserve_mem(pmm);
    send_uart_string("  [KERNEL/PMM:INFO] Reserve 1: ");
    send_uart_hex_32(pmm_test_1);

    uint32_t pmm_test_2 = reserve_mem(pmm);
    send_uart_string("\n  [KERNEL/PMM:INFO] Reserve 2: ");
    send_uart_hex_32(pmm_test_2);

    uint32_t pmm_test_3 = reserve_mem(pmm);
    send_uart_string("\n  [KERNEL/PMM:INFO] Reserve 3: ");
    send_uart_hex_32(pmm_test_3);

    if (pmm_test_1 == pmm_test_2 || pmm_test_2 == pmm_test_3 || pmm_test_3 == pmm_test_1) {
        send_uart_string("\n\n[KERNEL/PMM:ERR:FATAL] PMM test failed: 1 or more reserves reused a non freed page");
    }

    send_uart_string("\n  [KERNEL/PMM:INFO] Freeing 1\n");
    free_mem(pmm, pmm_test_1);

    uint32_t pmm_test_4 = reserve_mem(pmm);
    send_uart_string("  [KERNEL/PMM:INFO] Reserve 4: ");
    send_uart_hex_32(pmm_test_4);

    if (pmm_test_1 != pmm_test_4) {
        send_uart_string("\n\n[KERNEL/PMM:ERR:FATAL] PMM test failed: expected reserve 4 to use reserve 1's old location, it didn't");
        return;
    }

    free_mem(pmm, pmm_test_2);
    free_mem(pmm, pmm_test_3);
    free_mem(pmm, pmm_test_4);

    uintptr_t pml4 = make_pml4(pmm, mmap);
    main_pml4 = pml4;
    __asm__ volatile ("mov %0, %%cr3" : : "r"(pml4) : "memory");

    send_uart_string("\n\n[KERNEL/PMM:INFO] test success\n\n");
    send_uart_string("[KERNEL/VMM:INFO] VMM Test:\n");
    send_uart_string("[KERNEL/VMM:INFO] pml4 table addr: "); send_uart_hex_64(pml4);

    struct pagePointer page = find_page(main_pml4, (uintptr_t)kmain);
    send_uart_string("\n[KERNEL/VMM:INFO] kmain page addr: "); send_uart_hex_64((uintptr_t)page.entry);

    send_uart_string("\n[KERNEL/VMM:INFO] kmain page info: "); send_uart_hex_64(*page.entry);

    if (!get_present(*page.entry)) {
        send_uart_string("\n[KERNEL/VMM:ERR:FATAL] entry is't present, test failed");
        return;
    }
    send_uart_string("\n\n[KERNEL/VMM:INFO] kmain phys addr (actual, calculated): "); send_uart_hex_64((uintptr_t)kmain - HHDM_base);
    send_uart_hex_64(virt_to_phys(pml4, (uintptr_t)kmain));

    send_uart_string("\n\n[KERNEL/VMM:INFO] testing map 0xFFFFC00000000000: ");
    uintptr_t test_addr = reserve_mem(pmm) * 4096;
    bool map_test_success = map_addr(pmm, pml4, 0xFFFFC00000000000, test_addr, 0b11);
    if (!map_test_success) { send_uart_string("map failed (map returned false)"); return; }

    uintptr_t map_test_addr = 0xFFFFC00000000000;
    *(uint8_t *)map_test_addr = 0b10101010;
    if (*(uint8_t *)map_test_addr != 0b10101010) { send_uart_string("map failed (write didn't work)"); return; }
    send_uart_hex_32(*(uint8_t *)map_test_addr);
    *(uint8_t *)map_test_addr = 0b01010101;
    if (*(uint8_t *)map_test_addr != 0b01010101) { send_uart_string("map failed (write didn't work)"); return; }
    send_uart_hex_32(*(uint8_t *)map_test_addr);
    
    
    uint64_t unmaped = 0;
    if (!unmap_addr(pmm, pml4, 0xFFFFC00000000000, &unmaped)) { send_uart_string("[KERNEL/VMM:INFO] Failed (in the wrong way)"); return; } 
    /*
    send_uart_string("\n\n[KERNEL/VMM:DEBUG] testing unmap (should crash with pagefault)\n");
    *(uint8_t *)map_test_addr = 0b01010101;
    */
    free_mem(pmm, unmaped);

    send_uart_string("\n[KERNEL/VMM:INFO] test success\n[KERNEL/HEAP:INFO] starting heap test\n  [KERNEL/HEAP:INFO] allocating: ");
    init_kheap(pmm, pml4);
    for (int i = 0; i < 1000; i++){
        uint16_t *test = k_alloc_mem(10);
        send_uart_hex_64((uintptr_t)test);
        *test = i;
    }
    send_uart_string("\n  [KERNEl/HEAP:INFO] reading: ");
    for (int i = 0; i < 1000; i++) {
        send_uart_hex_64(16 + i * 32 + (uintptr_t)heap_start);
        send_uart_string(": ");
        send_uart_hex_32(*(uint16_t *)(16 + i * 32 + (uintptr_t)heap_start));
        send_uart_string(", ");
    }
    send_uart_string("\n  [KERNEl/HEAP:INFO] freeing: ");
    for (int i = 0; i < 1000; i++){
        send_uart_hex_64(16 + i * 32 + (uintptr_t)heap_start);
        k_free_mem((void *)(16 + i * 32 + (uintptr_t)heap_start));
    }
    send_uart_string("\n[KERNEL/HEAP:INFO] running split heap free test:\n  [KERNEL/HEAP:INFO] allocating: ");
    for (int i = 0; i < 5; i++) send_uart_hex_64((uintptr_t)k_alloc_mem(10));

    k_free_mem(heap_start + 16 + 32);
    k_free_mem(heap_start + 16 + 96);
    k_free_mem(heap_start + 16 + 64);
    k_free_mem(heap_start + 16 + 128);
    k_free_mem(heap_start + 16);

    send_uart_string("\n  [KERNEL/HEAP:INFO] testing if free is contunuous: ");
    void *test = k_alloc_mem(HEAP_SIZE - 32);
    send_uart_hex_64((uintptr_t)test);
    k_free_mem(test);

    struct process_data *sys_proc = init_sys_process(pmm, pml4);

    uint16_t divisor = 0x1234DE / 0x64;

    outb(0x43, 0x36);
    outb(0x40, (uint8_t)(divisor & 0xFF));
    outb(0x40, (uint8_t)((divisor >> 8) & 0xFF));

    irq_unmask(2);
    irq_unmask(1);
    irq_unmask(0);

    irq_unmask(14);
    irq_unmask(15);

    bool ata_init_success = ata_init();
    send_uart_string("\n\n[KERNEL/ATA:INFO] ata init status: ");
    send_uart_string(ata_init_success ? "SUCCESS" : "FAILED");

    asm volatile ("sti");

    send_uart_string("\n\n[KERNEL/ATA:INFO] testing read on page 0: ");
    uint16_t page0[256];
    bool readed = read_blocks(0, 1, page0);
    send_uart_string(readed ? "READ SUCCESS" : "READ FAIL");
    if (readed) {
        send_uart_string("\n[KERNEL/ATA:INFO] page 0: ");
        for (int i = 0; i < 128; i++) {
            send_uart_hex_32((page0[(i * 2) + 1] << 16) | page0[i * 2]);
        }
    }
    // test corrupts disk
    /*
    send_uart_string("\n\n[KERNEL/ATA:INFO] testing write to page 8: ");
    bool wrote = write_blocks(8, 1, page0);
    send_uart_string(wrote ? "WRITE SUCCESS" : "WRITE FAIL");
    */

    send_uart_string("\n[KERNEL/FILESYSTEM:INFO] mounting as FAT: ");
    struct fat_volume *pri_filesystem = mount_fat();
    if (pri_filesystem == NULL) send_uart_string("Failed to read FAT partition");
    else {
        send_uart_hex_32(pri_filesystem->sectors);
        send_uart_hex_32(pri_filesystem->bytes_per_sector);
        send_uart_hex_32(pri_filesystem->sectors_per_cluster);
        send_uart_hex_32(pri_filesystem->sectors_per_fat);

        send_uart_hex_32(pri_filesystem->fat_start);
        send_uart_hex_32(pri_filesystem->data_start);

        send_uart_hex_32(pri_filesystem->clusters);
        send_uart_hex_32(pri_filesystem->cluser_size);
    }

    send_uart_string("\n\n[KERNEL:INFO] Boot successfull!");
    
    make_thread(pmm, sys_proc, kernel_terminal);
    for (;;) switch_next_thread();
}