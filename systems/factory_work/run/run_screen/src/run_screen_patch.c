#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/run_screen/src/run_screen_data.h"
#include "systems/factory_work/run/run_screen/src/run_screen_words.h"
#include "systems/factory_work/run/run_tools/run_tools_text.h"

typedef void (*run_screen_say)(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row);

const run_screen_patch *run_screen_shown_patch(const run_screen_sight *sight) {
    if (sight == NULL || sight->screen == NULL || sight->screen->patch.open == 0u) return NULL;
    return &sight->screen->patch;
}

static bool is_whole(const run_screen_patch *patch) {
    return patch != NULL && patch->status == RUN_SHOW_WHOLE && patch->part < patch->parts;
}

static bool is_read(const run_screen_patch *patch) {
    return is_whole(patch) && patch->read >= patch->parts;
}

static bool is_same(const run_screen_patch *patch, const run_ledger_row *row) {
    if (patch == NULL || row == NULL || patch->bytes != row->patch_bytes) return false;
    return memcmp(patch->hash, row->patch, sizeof patch->hash) == 0;
}

bool run_screen_patch_named(const run_screen_sight *sight) {
    const run_screen_patch *patch = run_screen_shown_patch(sight);
    return patch != NULL && run_ledger_can(run_ledger_find(sight->ledger, patch->run_id), RUN_VERB_PUBLISH);
}

bool run_screen_patch_noted(const run_screen_sight *sight) {
    const run_screen_patch *patch = run_screen_shown_patch(sight);
    return patch != NULL && (patch->marked > 0u || !is_whole(patch));
}

static void say_run(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    (void)row;
    core_buf_put_u64(into, patch->run_id);
}

static void say_title(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    run_screen_put_count(into, "Patch of run ", patch->run_id, "");
    if (row == NULL) return;
    run_screen_put_count(into, ", issue #", row->issue, ": ");
    run_screen_put_state(into, row);
}

static void say_facts(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    run_screen_put_word(into, "Patch ");
    run_tools_put_hash(into, patch->hash);
    run_screen_put_count(into, ", ", patch->bytes, " bytes");
    if (row != NULL) {
        run_screen_put_count(into, ", ", row->files, row->files == 1u ? " file, +" : " files, +");
        core_buf_put_u64(into, row->added);
        run_screen_put_count(into, " -", row->removed, "");
    }
    if (!is_whole(patch)) return;
    run_screen_put_count(into, ". Part ", (uint64_t)patch->part + 1u, " of ");
    run_screen_put_count(into, "", patch->parts, "");
    if (is_read(patch)) {
        run_screen_put_word(into, ".");
        return;
    }
    run_screen_put_count(into, ", ", patch->read, " opened. Publish needs all parts opened.");
}

static void say_note(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    (void)row;
    if (!is_whole(patch)) {
        run_screen_put_word(into, "The stored patch is missing or does not match this hash, so its text is not shown and Publish is off.");
        return;
    }
    if (patch->marked > 0u) run_tools_say_marked(into, patch->marked, patch->lines);
}

static void put_name(json_writer_t *writer, const run_screen_sight *sight, const run_ledger_row *row, core_buf_t *words) {
    core_buf_truncate(words, 0);
    if (row != NULL && run_ledger_can(row, RUN_VERB_PUBLISH)) {
        run_screen_put_word(words, "Pull request title: ");
        run_tools_say_title(words, sight->issues, row->issue);
    }
    run_screen_put_member(writer, "name", core_buf_str(words));
}

static void say_back(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    (void)row;
    core_buf_put_u64(into, patch->part == 0u ? 0u : patch->part - 1u);
}

static void say_next(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    (void)row;
    core_buf_put_u64(into, (uint64_t)patch->part + 1u);
}

static void put_flag(json_writer_t *writer, const char *key, bool lit) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_bool(writer, lit);
}

static void put_flags(json_writer_t *writer, const run_screen_patch *patch, const run_ledger_row *row) {
    bool whole = is_whole(patch);
    put_flag(writer, "publish", is_read(patch) && is_same(patch, row) && run_ledger_can(row, RUN_VERB_PUBLISH));
    put_flag(writer, "earlier", whole && patch->part > 0u);
    put_flag(writer, "later", whole && patch->part + 1u < patch->parts);
}

static void put_open(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words) {
    static const char *const keys[] = {"run", "title", "facts", "note", "back", "next"};
    static const run_screen_say says[] = {say_run, say_title, say_facts, say_note, say_back, say_next};
    const run_screen_patch *patch = &sight->screen->patch;
    const run_ledger_row *row = run_ledger_find(sight->ledger, patch->run_id);
    for (size_t index = 0; index < sizeof keys / sizeof keys[0]; index++) {
        core_buf_truncate(words, 0);
        says[index](words, patch, row);
        run_screen_put_member(writer, keys[index], core_buf_str(words));
    }
    put_name(writer, sight, row, words);
    put_flags(writer, patch, row);
}

void run_screen_put_patch(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words) {
    json_w_begin_object(writer);
    if (run_screen_shown_patch(sight) != NULL) put_open(writer, sight, words);
    json_w_end_object(writer);
}
