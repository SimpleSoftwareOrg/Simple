#include "apps/factory/handback/handback.h"

#include <string.h>

#include "apps/factory/handback/src/handback_facts.h"
#include "lib/io/posix_rand/posix_rand.h"

enum { HANDBACK_REFUSALS = 8 };

static ports_lock_err_t own_acquire(void *context, core_str_t key, uint64_t deadline) {
    bool *locked = context;
    (void)key;
    (void)deadline;
    if (*locked) return PORTS_LOCK_E_BUSY;
    *locked = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t own_release(void *context) {
    bool *locked = context;
    *locked = false;
    return PORTS_LOCK_OK;
}

static bool own_held(void *context) {
    const bool *locked = context;
    return *locked;
}

static const ports_lock_ops_t own_lock = {.acquire = own_acquire, .release = own_release, .held = own_held};

static bool starts_nothing(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    return true;
}

bool handback_side_init(handback_side *side, const evhost_config *host) {
    memset(side, 0, sizeof *side);
    side->base = host;
    return posix_clock_init_real(&side->clock);
}

static void fill_config(handback_side *side) {
    evhost_config *config = &side->config;
    *config = *side->base;
    config->files = side->args.files;
    config->file_name = side->args.file_name;
    config->lock = (ports_lock_t){.ops = &own_lock, .ctx = &side->locked};
    config->lock_key = side->args.file_name;
    config->wall = posix_wall_port(&side->clock);
    config->random = prand_port();
    config->outlet = (evhost_outlet){.context = NULL, .deliver = starts_nothing};
    config->guard = &side->guard;
    config->refusal_limit = HANDBACK_REFUSALS;
    config->reserve_bytes = evhost_drain_bytes(config);
    config->skip_rule = side->args.skip_rule;
    config->skip_kinds = side->skips;
    config->skip_kind_count = side->args.skip_kind_count;
}

static evhost_rc open_host(handback_side *side) {
    fill_config(side);
    memset(&side->report, 0, sizeof side->report);
    return evhost_open(&side->host, &side->config, &side->report);
}

static void tell_open(const evhost_report *report, evhandback_open_result *result) {
    *result = (evhandback_open_result){.result = report->result,
                                       .skipped_kinds = report->skipped_kinds,
                                       .skipped_kind_count = report->skipped_kind_count,
                                       .more_skipped_kinds = report->more_skipped_kinds,
                                       .skipped = report->skipped,
                                       .future_systems = report->future_systems,
                                       .ahead_catalogs = report->ahead_catalogs,
                                       .system = report->system,
                                       .seq = report->seq,
                                       .offset = report->offset};
}

static evhost_rc side_open(void *context, const evhandback_open_args *args, evhandback_open_result *result) {
    handback_side *side = context;
    evhost_rc opened;
    if (args->skip_kind_count > EVHOST_MAX_SKIPPED_KINDS) return EVHOST_ARG;
    side->args = *args;
    side->restarted = false;
    if (args->skip_kind_count > 0) memcpy(side->skips, args->skip_kinds, args->skip_kind_count * sizeof side->skips[0]);
    opened = open_host(side);
    tell_open(&side->report, result);
    result->result = opened;
    return opened;
}

static evhost_rc side_push(void *context, const evhost_input *input) {
    handback_side *side = context;
    return evhost_push(&side->host, input);
}

static evhost_rc side_run(void *context, evhost_ran *ran) {
    handback_side *side = context;
    return evhost_run(&side->host, ran);
}

static bool restart(handback_side *side) {
    evhost_ran ran;
    evhost_rc result = EVHOST_OK;
    if (side->restarted) return true;
    evhost_close(&side->host);
    if (open_host(side) != EVHOST_OK) return false;
    for (uint32_t groups = 0; groups < EVHANDBACK_MAX_RUN_CALLS && result == EVHOST_OK;) {
        result = evhost_run(&side->host, &ran);
        if (ran.steps > 0) groups++;
    }
    side->restarted = result == EVHOST_IDLE;
    return side->restarted;
}

static bool side_look(void *context, uint16_t question, evhandback_answer *answer) {
    handback_side *side = context;
    if (!restart(side) || !handback_answer(&side->host, question, answer)) return false;
    return question != HANDBACK_LEDGER || handback_held(handback_projects(&side->host), side->held, sizeof side->held);
}

static void side_close(void *context) {
    handback_side *side = context;
    evhost_close(&side->host);
}

evhandback_program handback_side_program(handback_side *side) {
    return (evhandback_program){.context = side,
                                .max_reason = EV_REFUSED_BLOB_WINDOWS,
                                .open = side_open,
                                .push = side_push,
                                .run = side_run,
                                .look = side_look,
                                .close = side_close};
}
