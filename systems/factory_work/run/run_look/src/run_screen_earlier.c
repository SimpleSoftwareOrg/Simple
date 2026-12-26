#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/run_look/src/run_screen_data.h"
#include "systems/factory_work/run/run_say/run_say.h"

typedef struct run_screen_act {
    const char *key;
    uint8_t verb;
    uint8_t looks;
    uint8_t reserved[6];
} run_screen_act;

static const run_screen_act run_screen_acts[] = {
    {.key = "publish", .verb = RUN_VERB_PUBLISH},
    {.key = "drop", .verb = RUN_VERB_DISCARD, .looks = 1},
    {.key = "discard", .verb = RUN_VERB_DISCARD}, {.key = "retry", .verb = RUN_VERB_RETRY}};

typedef struct run_screen_picks {
    const run_ledger_row *rows[RUN_SCREEN_EARLIER_MAX];
    uint32_t count;
    uint32_t left;
    uint32_t pending;
    uint32_t reserved;
} run_screen_picks;

static void keep(run_screen_picks *picks, const run_ledger_book *ledger, const run_ledger_row *row, bool ready) {
    bool flight = run_ledger_in_flight(row);
    if (picks->count == RUN_SCREEN_EARLIER_MAX || (!flight && picks->count + picks->pending >= RUN_SCREEN_EARLIER_MAX)) {
        if (ready && run_ledger_may_publish(ledger, row)) picks->left++;
        return;
    }
    if (flight && picks->pending > 0u) picks->pending--;
    picks->rows[picks->count] = row;
    picks->count++;
}

static void pick(run_screen_picks *picks, const run_screen_sight *sight, bool ready) {
    const run_ledger_book *ledger = sight->ledger;
    const run_ledger_row *above = run_ledger_second(sight->ledger);
    for (uint32_t place = ledger->used - 1u; place > 0u; place--) {
        const run_ledger_row *row = &ledger->rows[place - 1u];
        if (row == above || run_ledger_worth_a_look(row) != ready) continue;
        keep(picks, ledger, row, ready);
    }
}

static run_screen_picks picks_of(const run_screen_sight *sight) {
    run_screen_picks picks = {.count = 0};
    if (run_screen_earlier(sight) == 0u) return picks;
    picks.pending = run_ledger_earlier_in_flight(sight->ledger);
    pick(&picks, sight, true);
    pick(&picks, sight, false);
    return picks;
}

static bool makes_sense(const run_screen_sight *sight, const run_ledger_row *row, const run_screen_act *act) {
    if (act->verb == RUN_VERB_RETRY && run_screen_full(sight)) return false;
    if (act->looks != 0u) return run_ledger_worth_a_look(row);
    if (act->verb == RUN_VERB_DISCARD && run_ledger_worth_a_look(row)) return false;
    if (act->verb == RUN_VERB_PUBLISH) return run_ledger_may_publish(sight->ledger, row);
    return run_ledger_can(row, act->verb);
}

static void put_acts(json_writer_t *writer, const run_screen_sight *sight, const run_ledger_row *row, core_str_t run) {
    for (size_t index = 0; index < sizeof run_screen_acts / sizeof run_screen_acts[0]; index++) {
        const run_screen_act *act = &run_screen_acts[index];
        json_w_key(writer, core_str_from_cstr(act->key));
        json_w_begin_array(writer);
        if (makes_sense(sight, row, act)) {
            json_w_begin_object(writer);
            run_screen_put_member(writer, "id", run);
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
    run_screen_say_earlier(words, sight, row);
    json_w_begin_object(writer);
    run_screen_put_member(writer, "id", (core_str_t){core_buf_cstr(words), digits});
    run_screen_put_member(writer, "t", (core_str_t){core_buf_cstr(words) + digits, core_buf_len(words) - digits});
    put_acts(writer, sight, row, (core_str_t){core_buf_cstr(words), digits});
    json_w_end_object(writer);
}

static void put_left(json_writer_t *writer, uint32_t left, core_buf_t *words) {
    core_buf_truncate(words, 0);
    run_words_count(words, "", left, " more can be published. Publish or discard one of these to see the next.");
    run_screen_put_last(writer, words);
}

void run_screen_put_earlier(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words) {
    run_screen_picks picks = picks_of(sight);
    json_w_begin_array(writer);
    for (uint32_t index = 0; index < picks.count; index++) put_row(writer, sight, picks.rows[index], words);
    if (picks.left > 0u) put_left(writer, picks.left, words);
    json_w_end_array(writer);
}
