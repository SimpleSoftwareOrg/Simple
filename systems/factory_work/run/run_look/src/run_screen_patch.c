#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/run_look/src/run_screen_data.h"
#include "systems/factory_work/run/run_say/run_say.h"
#include "systems/factory_work/run/run_tools_text/run_tools_text.h"

typedef void (*run_screen_say)(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row);
typedef void (*run_screen_tell)(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row);

const run_screen_patch *run_screen_shown_patch(const run_screen_sight *sight) {
    if (sight == NULL || sight->screen == NULL || sight->screen->patch.open == 0u || run_screen_shown_disk(sight)) return NULL;
    return &sight->screen->patch;
}

static bool is_whole(const run_screen_patch *patch) {
    return patch != NULL && patch->status == RUN_SHOW_WHOLE && patch->part < patch->parts;
}

static bool is_said(const run_screen_patch *patch) {
    return patch != NULL && patch->what == RUN_SHOW_SAID;
}

static bool is_note(const run_screen_patch *patch) {
    return patch != NULL && patch->what == RUN_SHOW_NOTE;
}

static bool is_log(const run_screen_patch *patch) {
    return patch != NULL && patch->what == RUN_SHOW_LOG;
}

static bool is_other(const run_screen_patch *patch) {
    return is_said(patch) || is_note(patch) || is_log(patch);
}

static bool is_read(const run_screen_patch *patch) {
    return !is_other(patch) && is_whole(patch) && patch->read.parts >= patch->parts;
}

static bool is_refused(const run_screen_patch *patch, const run_ledger_row *row) {
    return !is_other(patch) && row != NULL && row->refused != 0u;
}

static bool is_failed(const run_screen_patch *patch, const run_ledger_row *row) {
    return !is_other(patch) && run_screen_unpublished(row);
}

static bool is_cut_off(const run_screen_patch *patch, const run_ledger_row *row) {
    return !is_other(patch) && run_ledger_half_done(row);
}

static bool can_publish(const run_screen_sight *sight, const run_ledger_row *row) {
    return run_screen_opened(sight->screen, row) && run_ledger_may_publish(sight->ledger, row);
}

bool run_screen_patch_publish(const run_screen_sight *sight) {
    const run_screen_patch *patch = run_screen_shown_patch(sight);
    return patch != NULL && can_publish(sight, run_ledger_find(sight->ledger, patch->run_id));
}

bool run_screen_patch_named(const run_screen_sight *sight) {
    const run_screen_patch *patch = run_screen_shown_patch(sight);
    return patch != NULL && !is_other(patch) && run_ledger_can(run_ledger_find(sight->ledger, patch->run_id), RUN_VERB_PUBLISH);
}

bool run_screen_patch_kept(const run_screen_sight *sight) {
    const run_screen_patch *patch = run_screen_shown_patch(sight);
    return patch != NULL && !is_other(patch) && run_ledger_worth_a_look(run_ledger_find(sight->ledger, patch->run_id));
}

bool run_screen_patch_noted(const run_screen_sight *sight) {
    const run_screen_patch *patch = run_screen_shown_patch(sight);
    if (patch == NULL) return false;
    const run_ledger_row *row = run_ledger_find(sight->ledger, patch->run_id);
    if (is_log(patch)) return run_screen_log_noted(sight, row);
    return (patch->marked > 0u && !is_note(patch)) || !is_whole(patch) || is_refused(patch, row) || is_failed(patch, row) || is_cut_off(patch, row);
}

static void say_run(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    (void)row;
    core_buf_put_u64(into, patch->run_id);
}

static void say_title(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row) {
    const run_screen_patch *patch = &sight->screen->patch;
    if (is_log(patch)) {
        run_screen_say_log_title(into, sight, patch->run_id, row);
        return;
    }
    if (is_note(patch)) {
        run_words_count(into, "Note sent for run ", patch->run_id, "");
        run_screen_put_project(into, sight, row);
        return;
    }
    run_words_count(into, is_said(patch) ? "What the agent says, run " : "Patch of run ", patch->run_id, "");
    if (row == NULL) return;
    run_words_count(into, ", #", row->issue, "");
    run_screen_put_project(into, sight, row);
    run_words_put(into, ": ");
    run_screen_put_state(into, row);
}

static void say_part(core_buf_t *into, const run_screen_patch *patch) {
    if (!is_whole(patch)) return;
    run_words_count(into, ". Part ", (uint64_t)patch->part + 1u, " of ");
    run_words_count(into, "", patch->parts, "");
}

static void say_source(core_buf_t *into, const run_screen_patch *patch) {
    run_words_put(into, "Words of the agent, not checked by the factory");
    say_part(into, patch);
    run_words_put(into, ".");
}

static void say_size(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    run_words_put(into, "Patch ");
    run_tools_put_hash(into, patch->hash);
    run_words_count(into, ", ", patch->bytes, " bytes");
    if (row != NULL) {
        run_words_count(into, ", ", row->files, row->files == 1u ? " file, +" : " files, +");
        core_buf_put_u64(into, row->added);
        run_words_count(into, " -", row->removed, "");
    }
}

static void say_sent(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    run_words_count(into, "Sent to start this run from the patch of run ", row == NULL ? 0u : row->parent, "");
    if (patch->parts > 1u) say_part(into, patch);
    run_words_put(into, ".");
}

static void say_facts(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    if (is_note(patch)) {
        say_sent(into, patch, row);
        return;
    }
    if (is_said(patch)) {
        say_source(into, patch);
        return;
    }
    say_size(into, patch, row);
    say_part(into, patch);
    if (!is_whole(patch)) return;
    if (is_read(patch) || is_refused(patch, row) || is_cut_off(patch, row)) {
        run_words_put(into, ".");
        return;
    }
    run_words_count(into, ", ", patch->read.parts, patch->read.parts == 0u ? " shown: open the patch again." : " shown. Publish needs all.");
}

static void say_refused(core_buf_t *into, const run_ledger_row *row) {
    run_words_put(into, "Publish is off for good: ");
    run_words_reason(into, RUN_STAGE_PUBLISH, row->refused);
    run_words_put(into, ".");
}

static bool say_publish(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    if (is_refused(patch, row)) {
        say_refused(into, row);
        return true;
    }
    if (is_cut_off(patch, row)) {
        run_words_put(into, "Publish is off: the agent ");
        run_words_put(into, run_ledger_never_started(row) ? "did not start." : "was cut off, so its work may be half done.");
        return true;
    }
    if (!is_failed(patch, row)) return false;
    run_screen_say_unpublished(into, row);
    run_words_put(into, " Publish is still possible.");
    return true;
}

static void say_missing(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    if (is_whole(patch)) return;
    if (!run_screen_note_withheld(row)) {
        run_words_put(into, "The note is no longer kept.");
        return;
    }
    run_words_put(into, row->reason == RUN_BRIEF_WHY_SECRET ? "Not shown: a key or a login token is in the note or in the issue."
                                                            : "Not shown: the note was not checked for a key.");
}

static void say_note(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    if (is_note(patch)) {
        say_missing(into, patch, row);
        return;
    }
    if (is_said(patch)) {
        if (!is_whole(patch)) run_words_put(into, "The stored text cannot be read, so it is not shown.");
        else run_words_count(into, "Places that look like a key or a path of this machine: ", patch->marked,
                             ". Stars hide them in its message and commands, not in the claimed checks.");
        return;
    }
    if (!is_whole(patch)) {
        run_words_put(into, "The stored patch is missing or does not match this hash, so its text is not shown and Publish is off.");
        return;
    }
    if (say_publish(into, patch, row) && patch->marked > 0u) core_buf_put_char(into, ' ');
    if (patch->marked > 0u) run_tools_say_marked(into, patch->marked, patch->lines);
}

static void say_words(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    if (is_other(patch) || row == NULL) return;
    run_tools_say_said(into, row);
    run_words_put(into, row->has_report != 0u && run_ledger_claims(row) == RUN_SAID_CLAIMS_NEXT ? ". Its claimed checks go public." : ".");
}

static void say_what(core_buf_t *into, const run_screen_patch *patch, const run_ledger_row *row) {
    (void)row;
    core_buf_put_u64(into, patch->what);
}

static void put_name(json_writer_t *writer, const run_screen_sight *sight, const run_ledger_row *row, core_buf_t *words) {
    core_buf_truncate(words, 0);
    if (run_screen_patch_named(sight)) {
        run_words_put(words, "Pull request title: ");
        run_tools_say_title(words, sight->issues, row);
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

static void put_flags(json_writer_t *writer, const run_screen_sight *sight, const run_ledger_row *row) {
    const run_screen_patch *patch = &sight->screen->patch;
    bool whole = is_whole(patch);
    put_flag(writer, "publish", can_publish(sight, row));
    put_flag(writer, "earlier", whole && patch->part > 0u);
    put_flag(writer, "later", whole && patch->part + 1u < patch->parts);
    put_flag(writer, "said", run_ledger_has_words(row));
    put_flag(writer, "patch", run_ledger_has_patch(row));
    put_flag(writer, "stop", row != NULL && row->halt == RUN_HALT_NONE && run_ledger_can(row, RUN_VERB_STOP));
}

static void say_page(core_buf_t *words, const run_screen_sight *sight, const run_ledger_row *row, size_t index) {
    static const run_screen_say says[] = {say_run, NULL, say_facts, say_note, say_back, say_next, say_words, say_what};
    static const run_screen_tell tells[] = {NULL, say_title, run_screen_say_log_facts, run_screen_say_log_note, NULL, NULL, NULL, NULL};
    const run_screen_patch *patch = &sight->screen->patch;
    core_buf_truncate(words, 0);
    if (says[index] == NULL || (is_log(patch) && tells[index] != NULL)) tells[index](words, sight, row);
    else says[index](words, patch, row);
}

static void put_open(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words) {
    static const char *const keys[] = {"run", "title", "facts", "note", "back", "next", "words", "what"};
    const run_ledger_row *row = run_ledger_find(sight->ledger, sight->screen->patch.run_id);
    for (size_t index = 0; index < sizeof keys / sizeof keys[0]; index++) {
        say_page(words, sight, row, index);
        run_screen_put_member(writer, keys[index], core_buf_str(words));
    }
    put_name(writer, sight, row, words);
    core_buf_truncate(words, 0);
    run_screen_say_chain(words, sight);
    run_screen_put_member(writer, "chain", core_buf_str(words));
    core_buf_truncate(words, 0);
    run_screen_say_held(words, sight);
    run_screen_put_member(writer, "held", core_buf_str(words));
    core_buf_truncate(words, 0);
    run_screen_say_guard(words, sight);
    run_screen_put_member(writer, "guard", core_buf_str(words));
    put_flags(writer, sight, row);
}

void run_screen_put_patch(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words) {
    json_w_begin_object(writer);
    if (run_screen_shown_patch(sight) != NULL) put_open(writer, sight, words);
    json_w_end_object(writer);
}
