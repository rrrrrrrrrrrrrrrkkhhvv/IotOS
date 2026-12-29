#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "kernel-init.h"
#include "pmm.h"
#include "vmm.h"
#include "kheap.h"
#include "thread-man.h"
#include "idt.h"

extern void switch_thread(struct thread_data *old, struct thread_data *new);
extern void thread_init();

static struct thread_data *current_thread;
static uint8_t thread_stacks[SYS_MAX_THREADS / 8];

__attribute__((force_align_arg_pointer))
void thread_end() {
    uint64_t int_flags = disable_int();
    current_thread->status = THREAD_STAT_KILLED;
    enable_int(int_flags);
    switch_next_thread();
}

struct pageTable *make_user_page_table(struct pmm_info *pmm, struct pageTable *base_table) {
    uint32_t pml4_page = reserve_mem(pmm);
    struct pageTable *pml4 = (struct pageTable *)((pml4_page * 4096) + HHDM_base);
    for (int i = 0; i < 512; i++) pml4->table[i] = 0;
    for (int i = 256; i < 512; i++) pml4->table[i] = base_table->table[i];
    return pml4;
}

void delete_user_page_table(struct pmm_info *pmm, uintptr_t table_phys, uint8_t level) {
    struct pageTable *table = (struct pageTable *)(table_phys + HHDM_base);
    if (level == 4) {
        for (int i = 0; i < 256; i++) {
            if (get_present(table->table[i])) delete_user_page_table(pmm, get_next(table->table[i]), 3);
        }
    }
    if (level == 3 || level == 2) {
        for (int i = 0; i < 512; i++) {
            if (get_present(table->table[i])) delete_user_page_table(pmm, get_next(table->table[i]), level - 1);
        }
    }
    if (level == 1) {
        for (int i = 0; i < 512; i++) {
            if (get_present(table->table[i])) free_mem(pmm, get_next(table->table[i]) / 4096);
        }
    }
    free_mem(pmm, ((uintptr_t)table - HHDM_base) / 4096);
}

bool make_thread(struct pmm_info *pmm, struct process_data *process, void (*func)(void)) {
    uint64_t int_flags = disable_int();

    struct thread_data *new_thread = k_alloc_mem(sizeof(struct thread_data));
    if ((uintptr_t)new_thread == 0) {
        enable_int(int_flags);
        return false;
    }
    new_thread->status = THREAD_STAT_ALIVE;
    new_thread->process = process;

    uintptr_t new_kstack = (uintptr_t)reserve_mem(pmm) * 4096;
    if ((uintptr_t)new_kstack == 0) {
        k_free_mem(new_thread);
        enable_int(int_flags);
        return false;
    }

    uintptr_t new_stack;
    if (process->user) {
        new_stack = (uintptr_t)reserve_mem(pmm) * 4096;
        if ((uintptr_t)new_stack == 0) {
            free_mem(pmm, new_kstack / 4096);
            k_free_mem(new_thread);
            enable_int(int_flags);
            return false;
        }
        map_addr(pmm, process->pml4, USRSTACK_VBASE + (new_thread->proc_thread_idx * 4096 * 16), new_stack, VMM_PRESENT | VMM_WRITE | VMM_USER | VMM_NOEXEC);
        new_stack = USRSTACK_VBASE + (new_thread->proc_thread_idx * 4096 * 16);
    } else {
        new_stack = new_kstack;
    }

    for ( uint16_t i = 0; i <= SYS_MAX_THREADS; i++ ) {
        if (i == SYS_MAX_THREADS) {
            free_mem(pmm, new_kstack / 4096);
            k_free_mem(new_thread);
            enable_int(int_flags);
            return false;
        }
        if (((thread_stacks[i / 8] >> (i % 8)) & 1) == 0) {
            map_addr(pmm, main_pml4, (i * 4096) + KSTACK_BASE, new_kstack, VMM_PRESENT | VMM_WRITE);
            new_kstack = (i * 4096) + KSTACK_BASE;
            thread_stacks[i / 8] |= 1 << (i % 8);
            break;
        }
    }

    new_thread->k_stack_base = new_kstack;
    if (process->user) { 
        new_thread->stack_base = new_stack;
        new_thread->stack_ptr = new_stack + 4096;
    } else {
        new_thread->stack_base = 0;
        new_thread->stack_ptr = 0;
    }

    new_thread->sleep_time = 0;

    new_kstack += 4088;
    *(uintptr_t *)new_kstack = (uintptr_t)thread_end;
    new_kstack -= 8;
    *(uintptr_t *)new_kstack = (uintptr_t)thread_init;
    new_kstack -= 8;
    *(uintptr_t *)new_kstack = new_thread->stack_ptr;
    new_kstack -= 8;
    *(uint64_t *)new_kstack = 0;
    new_kstack -= 8;
    *(uint64_t *)new_kstack = 0;
    new_kstack -= 8;
    *(uint64_t *)new_kstack = 0;
    new_kstack -= 8;
    *(uint64_t *)new_kstack = 0;
    new_kstack -= 8;
    *(uint64_t *)new_kstack = (uintptr_t)func;
    new_thread->k_stack_ptr = new_kstack;
    new_thread->next = current_thread->next;
    current_thread->next = new_thread;

    for (int i = 0; i < PROC_MAX_THREADS; i++) { if (process->threads[i] == 0) {
        process->threads[i] = new_thread;
        new_thread->proc_thread_idx = i;
        break;
    }}

    enable_int(int_flags);
    return true;
}

struct process_data *make_process(bool user, void (*init_func)(void)) {
    struct process_data *process = k_alloc_mem(sizeof(struct process_data));
    if (process == NULL) return NULL;
    for (int i = 0; i < PROC_MAX_THREADS; i++) process->threads[i] = 0;
    process->user = user;
    struct pageTable *proc_pml4 = make_user_page_table(pmm, (struct pageTable *)(main_pml4 + HHDM_base));
    process->pml4 = (uintptr_t)proc_pml4 - HHDM_base;
    if (!make_thread(pmm, process, init_func)) {
        delete_user_page_table(pmm, process->pml4, 4);
        k_free_mem(process);
        return NULL;
    }
    return process;
}

void idle_thread() {
    for (;;) {
        __asm__ volatile ("sti;hlt;");
    }
}

struct process_data *init_sys_process(struct pmm_info *pmm, uintptr_t pml4_phys) {
    struct process_data *new_process = k_alloc_mem(sizeof(struct process_data));
    if (new_process == NULL) return NULL;
    for (int i = 0; i < PROC_MAX_THREADS; i++) new_process->threads[i] = 0;
    new_process->user = false;
    new_process->pml4 = main_pml4;
    
    struct thread_data *new_thread = k_alloc_mem(sizeof(struct thread_data));
    new_process->threads[0] = new_thread;
    if (new_thread == NULL) {
        k_free_mem(new_process);
        return NULL;
    }
    new_thread->next = new_thread;
    new_thread->sleep_time = 0;
    new_thread->k_stack_base = 0;
    new_thread->k_stack_ptr = 0;
    current_thread = new_thread;
    new_thread->process = new_process;
    new_thread->status = THREAD_STAT_RUNNING;

    make_thread(pmm, new_process, idle_thread);

    return new_process;
}

void reap_thread(struct thread_data *thread) {
    if (thread->process) {
        if (thread->k_stack_base) { 
            uint16_t slot = (thread->k_stack_base - KSTACK_BASE) / 4096;
            thread_stacks[slot / 8] &= ~(1 << (slot % 8));
            free_mem(pmm, virt_to_phys(main_pml4, thread->k_stack_base) / 4096);
        }

        if (thread->stack_base) {
            uintptr_t stack_phys = 0;
            if (unmap_addr(pmm, thread->process->pml4, virt_to_phys(thread->process->pml4, thread->stack_base), &stack_phys)) free_mem(pmm, stack_phys / 4096);
        }

        uint8_t active_threads = 0;
        for (int i = 0; i < PROC_MAX_THREADS; i++) {
            if (thread->process->threads[i] == thread) thread->process->threads[i] = 0;
            if (thread->process->threads[i] != 0) active_threads++;
        }
        if (active_threads == 0) {
            if (thread->process->pml4 == main_pml4) panic("System process has no more active threads (how did you do that)", "KERNEL/THREADMAN");
            delete_user_page_table(pmm, thread->process->pml4, 4);
            k_free_mem(thread->process);
        }
    }

    k_free_mem(thread);
}

void switch_next_thread() {
    uint64_t int_flags = disable_int();
    struct thread_data *from_thread = current_thread;
    struct thread_data *prev_thread = current_thread;
    struct thread_data *next_thread = current_thread->next;
    while (next_thread->status != THREAD_STAT_ALIVE) {
        if (next_thread->status == THREAD_STAT_KILLED && next_thread != from_thread) {
            prev_thread->next = next_thread->next;
            reap_thread(next_thread);
            next_thread = prev_thread->next;
            continue;
        }
        else if (next_thread->status == THREAD_STAT_PAUSED){
            if (next_thread->sleep_time < clock_counter) {
                next_thread->status = THREAD_STAT_ALIVE;
            }
            prev_thread = next_thread;
            next_thread = next_thread->next;
            continue;
        }
        else if (next_thread->status  == THREAD_STAT_RUNNING) {
            enable_int(int_flags);
            return;
        }
        else if (from_thread == next_thread) {
            panic("broski all the threads died (how the freaky)", "KERNEL/THREADMAN");
        }
        prev_thread = next_thread;
        next_thread = next_thread->next;
    }
    if (current_thread->process->pml4 != next_thread->process->pml4) {
        __asm__ volatile (
            "mov %0, %%cr3" : : "r"(next_thread->process->pml4) : "memory"
        );
    }
    current_thread = next_thread;
    current_thread->status = THREAD_STAT_RUNNING;
    if (from_thread->status == THREAD_STAT_RUNNING)from_thread->status = THREAD_STAT_ALIVE;
    tss->RSP0 = current_thread->k_stack_base + 4096;
    switch_thread(from_thread, current_thread);
    enable_int(int_flags);
}