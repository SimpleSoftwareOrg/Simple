#include <string.h>

#include "lib/sim/nastyserve/tests/nastyserve_toy.h"

hostsim nastytoy_sim;

static root_config root;
static char kept_body[NASTYTOY_BODY_BYTES];

static const root_binding bindings[] = {
    {.system = 0, .kind = NASTYTOY_SEND, .driver = ROOT_DRIVER_SOCKET},
    {.system = 0, .kind = NASTYTOY_RECEIVED, .driver = ROOT_DRIVER_SOCKET},
    {.system = 0, .kind = NASTYTOY_REQUEST, .reply = NASTYTOY_ANSWERED, .driver = ROOT_DRIVER_HTTPS},
    {.system = 0, .kind = NASTYTOY_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = 0, .kind = NASTYTOY_WAKE, .driver = ROOT_DRIVER_CLOCK}};

static const hostsim_serve_ops nastytoy_serve_ops = {.serve = nastyserve_serve};

bool nastytoy_open(const nastytoy_plan *plan, nastyserve_config *config) {
    hostsim_config host = {.root = &root, .serve = &nastytoy_serve_ops, .serve_context = &nastykit_nasty};
    nastytoy_given = *plan;
    root = (root_config){.host = nastytoy_hosting(), .program = "nastytoy", .bindings = bindings,
                         .binding_count = sizeof bindings / sizeof bindings[0], .front = 0,
                         .issuer_kind = NASTYTOY_ISSUER, .keys_selector = "toy.keys",
                         .endpoints_selector = "toy.table"};
    nastykit_services_reset();
    config->clock = &nastytoy_sim.clock;
    if (!hostsim_init(&nastytoy_sim, &host) || !nastyserve_init(&nastykit_nasty, config)) return false;
    return hostsim_start(&nastytoy_sim) == HOSTSIM_RUNNING;
}

bool nastytoy_run(void) {
    if (hostsim_settle(&nastytoy_sim) != HOSTSIM_RUNNING) return false;
    return nastytoy_book_of()->placed == nastytoy_given.orders;
}

const nastytoy_book *nastytoy_book_of(void) {
    uint32_t bytes = 0;
    return hostsim_state(&nastytoy_sim, 0, "toy.book", &bytes);
}

typedef struct toy_search {
    nastytoy_answer *answer;
    uint32_t left;
} toy_search;

static bool see(void *context, const rawfile_record *record) {
    toy_search *search = context;
    nastytoy_answer *answer = search->answer;
    size_t body_len;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    if (record->head.kind != NASTYTOY_ANSWERED || search->left == 0) return true;
    search->left--;
    body_len = record->head.len - sizeof answer->fixed;
    if (search->left > 0 || record->payload == NULL || body_len > sizeof kept_body) return true;
    memcpy(&answer->fixed, record->payload, sizeof answer->fixed);
    memcpy(kept_body, record->payload + sizeof answer->fixed, body_len);
    answer->body = (core_str_t){.ptr = kept_body, .len = body_len};
    answer->time_us = record->head.time_us;
    return true;
}

bool nastytoy_told(uint32_t number, nastytoy_answer *answer) {
    toy_search search = {.answer = answer, .left = number};
    if (hostsim_running(&nastytoy_sim) && hostsim_stop(&nastytoy_sim) != ROOT_EXIT_OK) return false;
    answer->body = (core_str_t){NULL, 0};
    return hostsim_records(&nastytoy_sim, see, &search) == RAWFILE_OK && search.left == 0 && answer->body.ptr != NULL;
}

bool nastytoy_one(nastyserve_kind kind, uint32_t value, nastytoy_answer *answer) {
    const nastyserve_order order = {.host = NASTYKIT_SHOP, .kind = kind, .number = 1, .value = value};
    const nastytoy_plan plan = {.host = NASTYKIT_SHOP, .path = "/orders", .orders = 1};
    nastyserve_config config = nastykit_config(&order, 1);
    return nastytoy_open(&plan, &config) && nastytoy_run() && nastytoy_told(1, answer);
}

bool nastytoy_replays_same(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    return hostsim_replay(&nastytoy_sim, &report) == EVREPLAY_SAME;
}
