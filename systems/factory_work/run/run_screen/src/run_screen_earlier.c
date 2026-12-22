#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/run_screen/src/run_screen_data.h"
#include "systems/factory_work/run/run_screen/src/run_screen_words.h"

typedef struct run_screen_act {
    const char *key;
    uint8_t verb;
    uint8_t reserved[7];
} run_screen_act;

static const run_screen_act run_screen_acts[] = {
    {.key = "patch", .verb = RUN_VERB_PUBLISH}, {.key = "publish", .verb = RUN_VERB_PUBLISH},
    {.key = "discard", .verb = RUN_VERB_DISCARD}, {.key = "retry", .verb = RUN_VERB_RETRY}};

uint32_t run_screen_earlier(const run_screen_sight *sight) {
    const run_ledger_row *newest = run_screen_row(sight);
    uint32_t others = newest == NULL ? 0u : sight->ledger->used - 1u;
    return others < RUN_SCREEN_EARLIER_MAX ? others : RUN_SCREEN_EARLIER_MAX;
}

static bool makes_sense(const run_screen_sight *sight, const run_ledger_row *row, uint8_t verb) {
    if (verb == RUN_VERB_RETRY && run_screen_active(sight)) return false;
    return run_ledger_can(row, verb);
}

static void put_acts(json_writer_t *writer, const run_screen_sight *sight, const run_ledger_row *row, core_str_t run) {
    for (size_t index = 0; index < sizeof run_screen_acts / sizeof run_screen_acts[0]; index++) {
        const run_screen_act *act = &run_screen_acts[index];
        json_w_key(writer, core_str_from_cstr(act->key));
        json_w_begin_array(writer);
        if (makes_sense(sight, row, act->verb)) {
            json_w_begin_object(writer);
            run_screen_put_member(writer, "run", run);
            json_w_end_object(writer);
        }
        json_w_end_array(writer);
    }
}

static void put_row(json_writer_t *writer, const run_screen_sight *sight, const run_ledger_row *row, core_buf_t *words) {
    size_t digits;
    core_buf_truncate(words, 0);
    core_buf_put_u64(words, row->run_id);
    digits = core_buf_len(words);
    run_screen_say_earlier(words, row);
    json_w_begin_object(writer);
    run_screen_put_member(writer, "t", (core_str_t){core_buf_cstr(words) + digits, core_buf_len(words) - digits});
    put_acts(writer, sight, row, (core_str_t){core_buf_cstr(words), digits});
    json_w_end_object(writer);
}

void run_screen_put_earlier(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words) {
    uint32_t shown = run_screen_earlier(sight);
    json_w_begin_array(writer);
    for (uint32_t index = 0; index < shown; index++) {
        put_row(writer, sight, &sight->ledger->rows[sight->ledger->used - 2u - index], words);
    }
    json_w_end_array(writer);
}
