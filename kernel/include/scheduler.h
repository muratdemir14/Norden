#ifndef NORDEN_SCHEDULER_H
#define NORDEN_SCHEDULER_H
#include <stdbool.h>
#include <stdint.h>

typedef void (*norden_task_fn)(void);

bool scheduler_init(void);
bool scheduler_create_task(norden_task_fn entry);
void scheduler_run(void);
uint64_t *scheduler_on_timer(uint64_t *interrupt_frame);
uint64_t scheduler_task_count(void);
uint64_t scheduler_completed_count(void);
uint64_t scheduler_interrupt_count(void);

#endif
