#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/run_screen/src/run_screen_data.h"
#include "systems/factory_work/run/run_screen/src/run_screen_words.h"

static bool ran_beside(const run_ledger_row *row, const run_ledger_row *newest) {
    return run_ledger_works(row) || row->ended_us > newest->asked_us;
}

const run_ledger_row *run_screen_other(const run_screen_sight *sight) {
    const run_ledger_row *newest = run_screen_row(sight);
    const run_ledger_row *found = NULL;
    if (newest == NULL) return NULL;
    for (uint32_t place = sight->ledger->used - 1u; place > 0u; place--) {
        const run_ledger_row *row = &sight->ledger->rows[place - 1u];
        if (run_ledger_works(row)) return row;
        if (found == NULL && ran_beside(row, newest)) found = row;
    }
    return found;
}

static void put_stop(json_writer_t *writer, const run_ledger_row *row, core_str_t run) {
    json_w_key(writer, core_str_from_cstr("stop"));
    json_w_begin_array(writer);
    if (row->halt == RUN_HALT_NONE && run_ledger_can(row, RUN_VERB_STOP)) {
        json_w_begin_object(writer);
        run_screen_put_member(writer, "id", run);
        json_w_end_object(writer);
    }
    json_w_end_array(writer);
}

static void put_row(json_writer_t *writer, const run_screen_sight *sight, const run_ledger_row *row, core_buf_t *words) {
    size_t digits;
    core_buf_truncate(words, 0);
    core_buf_put_u64(words, row->run_id);
    digits = core_buf_len(words);
    run_screen_say_other(words, sight, row);
    json_w_begin_object(writer);
    run_screen_put_member(writer, "id", (core_str_t){core_buf_cstr(words), digits});
    run_screen_put_member(writer, "t", (core_str_t){core_buf_cstr(words) + digits, core_buf_len(words) - digits});
    put_stop(writer, row, (core_str_t){core_buf_cstr(words), digits});
    json_w_end_object(writer);
}

void run_screen_put_other(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words) {
    const run_ledger_row *row = run_screen_other(sight);
    json_w_begin_array(writer);
    if (row != NULL) put_row(writer, sight, row, words);
    json_w_end_array(writer);
}
