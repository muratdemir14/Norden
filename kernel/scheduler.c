#include "include/scheduler.h"
#include "include/irq.h"
#include <stddef.h>

#define SCHEDULER_MAX_TASKS 4U
#define TASK_STACK_SIZE 16384U
#define IRQ_FRAME_QWORDS 20U

typedef enum { TASK_UNUSED=0, TASK_READY, TASK_RUNNING, TASK_FINISHED } task_state_t;
typedef struct {
    uint64_t *rsp;
    norden_task_fn entry;
    volatile task_state_t state;
} task_t;

static task_t tasks[SCHEDULER_MAX_TASKS];
static uint8_t task_stacks[SCHEDULER_MAX_TASKS][TASK_STACK_SIZE] __attribute__((aligned(16)));
static uint64_t *boot_frame;
static volatile int current_task = -1;
static uint64_t task_total;
static volatile uint64_t task_completed;
static bool initialized;
static volatile bool active;
static volatile uint64_t scheduler_irq_count;
#define SCHEDULER_IRQ_WATCHDOG 50U
#define SCHEDULER_PIT_WATCHDOG_TICKS 300U

static void task_bootstrap(void);
static int find_next_task(void);

bool scheduler_init(void) {
    if (initialized) return false;
    for (size_t i=0;i<SCHEDULER_MAX_TASKS;++i) {
        tasks[i].rsp=0;
        tasks[i].entry=0;
        tasks[i].state=TASK_UNUSED;
    }
    boot_frame=0;
    current_task=-1;
    task_total=0;
    task_completed=0;
    active=false;
    scheduler_irq_count=0;
    initialized=true;
    return true;
}

bool scheduler_create_task(norden_task_fn entry) {
    if (!initialized || active || entry==0 || task_total>=SCHEDULER_MAX_TASKS) return false;
    for (size_t i=0;i<SCHEDULER_MAX_TASKS;++i) {
        if (tasks[i].state!=TASK_UNUSED) continue;
        uintptr_t top=(uintptr_t)&task_stacks[i][TASK_STACK_SIZE];
        top &= ~(uintptr_t)0xFULL;
        top -= 8U; /* SysV function-entry stack alignment after iretq. */
        uint64_t *frame=(uint64_t *)(top - IRQ_FRAME_QWORDS*sizeof(uint64_t));
        for (size_t j=0;j<IRQ_FRAME_QWORDS;++j) frame[j]=0;
        /* Layout must match irq_common's register pops and iretq frame. */
        frame[15]=48; /* vector */
        frame[16]=0;  /* synthetic error code */
        frame[17]=(uint64_t)(uintptr_t)task_bootstrap;
        frame[18]=0x08;   /* kernel code selector */
        frame[19]=0x202;  /* IF + reserved bit */
        tasks[i].rsp=frame;
        tasks[i].entry=entry;
        tasks[i].state=TASK_READY;
        ++task_total;
        return true;
    }
    return false;
}

static int find_next_task(void) {
    if (task_total==0 || task_completed>=task_total) return -1;
    for (size_t step=1;step<=SCHEDULER_MAX_TASKS;++step) {
        int base=current_task;
        size_t index=(size_t)((base+(int)step+(int)SCHEDULER_MAX_TASKS)%(int)SCHEDULER_MAX_TASKS);
        if (tasks[index].state==TASK_READY) return (int)index;
    }
    return -1;
}

uint64_t *scheduler_on_timer(uint64_t *interrupt_frame) {
    if (!active || interrupt_frame==0) return interrupt_frame;
    ++scheduler_irq_count;
    if (scheduler_irq_count > SCHEDULER_IRQ_WATCHDOG) {
        active=false;
        current_task=-1;
        return boot_frame ? boot_frame : interrupt_frame;
    }

    if (current_task>=0) {
        if (tasks[current_task].state==TASK_RUNNING) {
            tasks[current_task].rsp=interrupt_frame;
            tasks[current_task].state=TASK_READY;
        }
    } else {
        boot_frame=interrupt_frame;
    }

    if (task_completed>=task_total) {
        active=false;
        current_task=-1;
        return boot_frame ? boot_frame : interrupt_frame;
    }

    int next=find_next_task();
    if (next<0) {
        /* No runnable task remains: return safely to the boot context. */
        active=false;
        current_task=-1;
        return boot_frame ? boot_frame : interrupt_frame;
    }

    current_task=next;
    tasks[next].state=TASK_RUNNING;
    return tasks[next].rsp;
}

static void task_bootstrap(void) {
    if (current_task<0 || tasks[current_task].entry==0) {
        for (;;) __asm__ volatile ("sti; hlt" : : : "memory");
    }
    tasks[current_task].entry();
    tasks[current_task].state=TASK_FINISHED;
    ++task_completed;
    /* Yield now; periodic APIC ticks continue to preempt running tasks. */
    __asm__ volatile ("int $48" : : : "memory");
    for (;;) __asm__ volatile ("cli; hlt" : : : "memory");
}

void scheduler_run(void) {
    if (!initialized || active || task_total==0) return;
    active=true;

    /*
     * The boot task must sleep until an APIC timer interrupt arrives.
     * A long PAUSE polling loop is extremely slow under QEMU TCG and can
     * consume the entire CI timeout before the first scheduling tick.
     * HLT atomically waits for the interrupt; the IRQ handler saves this
     * boot frame, runs tasks, and restores it when scheduling completes.
     */
    while (task_completed<task_total && active &&
           scheduler_irq_count<=SCHEDULER_IRQ_WATCHDOG) {
        __asm__ volatile ("sti; hlt" : : : "memory");
    }
    __asm__ volatile ("cli" : : : "memory");
    if (task_completed<task_total) active=false;
}

uint64_t scheduler_task_count(void) { return task_total; }
uint64_t scheduler_completed_count(void) { return task_completed; }
uint64_t scheduler_interrupt_count(void) { return scheduler_irq_count; }
