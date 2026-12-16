#ifndef TOOLS_E2E_OUTSIDE_E2E_OUTSIDE_H
#define TOOLS_E2E_OUTSIDE_E2E_OUTSIDE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "tools/e2e/case/case.h"

enum {
    E2E_OUTSIDE_ICASH = 1,
    E2E_OUTSIDE_D1 = 2,
    E2E_OUTSIDE_VIVA = 4,
    E2E_OUTSIDE_ALL = 7,
    E2E_OUTSIDE_OPERATION_BYTES = 64,
    E2E_OUTSIDE_QUEUE = 4096,
    E2E_OUTSIDE_VENUE_BYTES = 2048,
    E2E_OUTSIDE_UNANSWERED = 0
};

typedef struct e2e_outside_request {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t body;
} e2e_outside_request;

typedef struct e2e_outside_route {
    const char *service;
    size_t length;
    char operation[E2E_OUTSIDE_OPERATION_BYTES];
} e2e_outside_route;

typedef struct e2e_outside_call {
    e2e_outside_request request;
    e2e_outside_route route;
} e2e_outside_call;

typedef struct e2e_outside_setup {
    uint32_t services;
    size_t venue_length;
    char venue[E2E_OUTSIDE_VENUE_BYTES];
} e2e_outside_setup;

typedef struct e2e_outside_queue {
    uint32_t count;
    uint32_t step[E2E_OUTSIDE_QUEUE];
} e2e_outside_queue;

bool e2e_outside_setup_venue(e2e_outside_setup *setup, uint32_t services, core_str_t venue);
bool e2e_outside_services_of(const char *text, uint32_t *services);
bool e2e_outside_credentials(core_buf_t *out, const e2e_outside_setup *setup);
bool e2e_outside_route_of(const e2e_outside_request *request, uint32_t services, e2e_outside_route *route);
core_str_t e2e_outside_operation(const e2e_outside_route *route);

void e2e_outside_queue_clear(e2e_outside_queue *queue);
bool e2e_outside_queue_add(e2e_outside_queue *queue, uint32_t step_index);
bool e2e_outside_queue_take(e2e_outside_queue *queue, const case_file *file, const e2e_outside_route *route,
                               uint32_t *step_index);

void e2e_outside_log(core_buf_t *log, uint32_t step_number, const e2e_outside_call *call, uint32_t status);

#endif
