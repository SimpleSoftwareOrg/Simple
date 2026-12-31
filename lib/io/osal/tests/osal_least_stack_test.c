#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/ports/ports.h"
#include "lib/io/osal/osal.h"

enum { LEAST_BYTES = OSAL_STACK_MIN + OSAL_STACK_RESERVE, ALIGNMENT = 16, OFFSET = 5 };

_Alignas(ALIGNMENT) static unsigned char least_stack[LEAST_BYTES + ALIGNMENT + OFFSET];
static int times_run;

static void count_run(void *context) {
    int *count = context;
    *count += 1;
}

static void runs_on(ctest_t *test, unsigned char *stack, size_t bytes) {
    const ports_osal_t *system = osal_port();
    const int before = times_run;
    ports_thread_t thread;
    const bool started = system->ops->thread_start(system->ctx, &thread, (ports_stack_t){stack, bytes},
            (ports_thread_run_t){count_run, &times_run}) == PORTS_OS_OK;
    CHECK(test, started);
    if (!started) return;
    CHECK_EQ_I64(test, system->ops->thread_join(system->ctx, &thread), PORTS_OS_OK);
    CHECK_EQ_I64(test, times_run, before + 1);
}

static void t_a_thread_runs_on_the_smallest_stack(ctest_t *test) {
    runs_on(test, least_stack, LEAST_BYTES);
}

static void t_a_thread_runs_on_the_smallest_stack_that_is_not_aligned(ctest_t *test) {
    runs_on(test, least_stack + OFFSET, LEAST_BYTES + ALIGNMENT);
}

CTEST_SUITE("osal_least_stack",
            {"a_thread_runs_on_the_smallest_stack", t_a_thread_runs_on_the_smallest_stack},
            {"a_thread_runs_on_the_smallest_stack_that_is_not_aligned",
             t_a_thread_runs_on_the_smallest_stack_that_is_not_aligned})
