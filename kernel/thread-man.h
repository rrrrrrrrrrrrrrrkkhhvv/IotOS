#ifndef THREAD_MANH
#define THREAD_MANH

#include <stdint.h>
#include <stdbool.h>

#define THREAD_STAT_ALIVE 0
#define THREAD_STAT_RUNNING 1
#define THREAD_STAT_PAUSED 2
#define THREAD_STAT_KILLED 3

#define PROC_MAX_THREADS 32
#define SYS_MAX_THREADS 4096

#define KSTACK_BASE 0xFFFFA00000000000
#define USRSTACK_VBASE 0x10000

struct process_data {
    uintptr_t pml4;
    bool user;
    struct thread_data *threads[PROC_MAX_THREADS];
};

struct thread_data {
    uintptr_t k_stack_ptr;
    uintptr_t k_stack_base;
    uintptr_t stack_ptr;
    uintptr_t stack_base;
    uint32_t sleep_time;
    uint8_t status;
    uint8_t proc_thread_idx;
    struct process_data *process;
    struct thread_data *next;
};

static inline uint64_t disable_int() {
    uint64_t out = 0;
    __asm__ volatile ("pushfq; pop %0; cli": "=r"(out) ::"memory");
    return out;
}
static inline void enable_int(uint64_t flags) {
    __asm__ volatile ("push %0; popfq":: "r"(flags) :"memory", "cc");
}

struct process_data *init_sys_process(struct pmm_info *pmm, uintptr_t pml4_phys);
void switch_next_thread();
bool make_thread(struct pmm_info *pmm, struct process_data *process, void (*func)(void));
struct process_data *make_process(bool user, void (*init_func)(void));

#endif