#include "include/scheduler.h"
#include <stddef.h>

#define SCHEDULER_MAX_TASKS 4U
#define TASK_STACK_SIZE 16384U

typedef enum { TASK_UNUSED=0, TASK_READY, TASK_RUNNING, TASK_FINISHED } task_state_t;
typedef struct {
    uint64_t rsp;
    norden_task_fn entry;
    task_state_t state;
} task_t;

static task_t tasks[SCHEDULER_MAX_TASKS];
static uint8_t task_stacks[SCHEDULER_MAX_TASKS][TASK_STACK_SIZE] __attribute__((aligned(16)));
static uint64_t boot_rsp;
static int current_task = -1;
static uint64_t task_total;
static uint64_t task_completed;
static bool initialized;
extern void norden_context_switch(uint64_t *old_rsp, uint64_t new_rsp);
static void task_bootstrap(void);
static __attribute__((noreturn)) void task_exit(void);

bool scheduler_init(void) {
    if (initialized) return false;
    for (size_t i=0;i<SCHEDULER_MAX_TASKS;++i) {
        tasks[i].rsp=0;
        tasks[i].entry=0;
        tasks[i].state=TASK_UNUSED;
    }
    boot_rsp=0;
    current_task=-1;
    task_total=0;
    task_completed=0;
    initialized=true;
    return true;
}

bool scheduler_create_task(norden_task_fn entry) {
    if (!initialized || entry==0 || task_total>=SCHEDULER_MAX_TASKS) return false;
    for (size_t i=0;i<SCHEDULER_MAX_TASKS;++i) {
        if (tasks[i].state!=TASK_UNUSED) continue;
        uintptr_t top=(uintptr_t)&task_stacks[i][TASK_STACK_SIZE];
        top &= ~(uintptr_t)0xFULL;
        uint64_t *stack=(uint64_t *)(top-64U);
        for (size_t j=0;j<7;++j) stack[j]=0;
        stack[6]=(uint64_t)(uintptr_t)task_bootstrap;
        tasks[i].rsp=(uint64_t)(uintptr_t)stack;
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
        size_t index=(size_t)((current_task+(int)step+(int)SCHEDULER_MAX_TASKS)%(int)SCHEDULER_MAX_TASKS);
        if (tasks[index].state==TASK_READY || tasks[index].state==TASK_RUNNING) return (int)index;
    }
    return -1;
}

void scheduler_yield(void) {
    if (!initialized || current_task<0) return;
    int next=find_next_task();
    if (next<0 || next==current_task) return;
    int previous=current_task;
    if (tasks[previous].state==TASK_RUNNING) tasks[previous].state=TASK_READY;
    current_task=next;
    tasks[next].state=TASK_RUNNING;
    norden_context_switch(&tasks[previous].rsp,tasks[next].rsp);
}

static void task_bootstrap(void) {
    if (current_task<0 || tasks[current_task].entry==0) task_exit();
    tasks[current_task].entry();
    task_exit();
}

static __attribute__((noreturn)) void task_exit(void) {
    if (current_task>=0 && tasks[current_task].state!=TASK_FINISHED) {
        tasks[current_task].state=TASK_FINISHED;
        ++task_completed;
    }
    int next=find_next_task();
    if (next>=0) {
        int previous=current_task;
        current_task=next;
        tasks[next].state=TASK_RUNNING;
        norden_context_switch(&tasks[previous].rsp,tasks[next].rsp);
    }
    norden_context_switch((uint64_t *)&tasks[current_task].rsp,boot_rsp);
    for (;;) __asm__ volatile ("cli; hlt");
}

void scheduler_run(void) {
    if (!initialized || current_task!=-1 || task_total==0) return;
    int first=find_next_task();
    if (first<0) return;
    current_task=first;
    tasks[first].state=TASK_RUNNING;
    norden_context_switch(&boot_rsp,tasks[first].rsp);
    current_task=-1;
}

uint64_t scheduler_task_count(void) { return task_total; }
uint64_t scheduler_completed_count(void) { return task_completed; }
