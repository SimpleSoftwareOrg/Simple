#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/factory_work/run/run_look/run_screen_page.h"
#include "systems/factory_work/run/run_look/src/run_screen_data.h"
#include "systems/factory_work/run/run_say/run_say.h"

enum { AGAIN_JSON_MAX = 320, AGAIN_NIBBLE_BITS = 4, AGAIN_NIBBLE_MASK = 15 };

static const char again_navigate[] =
    "{\"functionCall\":{\"@call\":\"navigate\",\"catalogId\":\"io.github.simplesoftwareorg.jui.nav.v1\",\"args\":{\"route\":\"";

static const run_ledger_row *row_of(const run_screen_sight *sight) {
    const run_screen_patch *patch = run_screen_shown_patch(sight);
    return patch == NULL ? NULL : run_ledger_find(sight->ledger, patch->run_id);
}

static bool is_whole(const run_screen_patch *patch) {
    return patch->what == RUN_SHOW_PATCH && patch->status == RUN_SHOW_WHOLE && patch->part < patch->parts;
}

bool run_screen_patch_offers(const run_screen_sight *sight) {
    const run_screen_patch *patch = run_screen_shown_patch(sight);
    const run_ledger_row *row = row_of(sight);
    return row != NULL && is_whole(patch) && run_ledger_goes_on(sight->ledger, row);
}

bool run_screen_patch_writes(const run_screen_sight *sight) {
    return row_of(sight) != NULL && run_screen_shown_patch(sight)->what == RUN_SHOW_PATCH;
}

static void say_started(core_buf_t *into, const run_ledger_book *ledger, const run_ledger_row *row) {
    if (row->parent == 0u) return;
    run_words_count(into, "Started from the patch of run ", row->parent, ".");
    if (run_ledger_unchanged(ledger, row)) run_words_put(into, " No change against it.");
}

static bool say_later(core_buf_t *into, const run_screen_sight *sight, const run_ledger_row *row) {
    const run_ledger_row *published = run_ledger_published_after(sight->ledger, row->run_id);
    const run_ledger_row *publishing = run_ledger_publishing_after(sight->ledger, row->run_id);
    const run_ledger_row *further = run_ledger_working_after(sight->ledger, row->run_id);
    const run_ledger_row *follower = run_ledger_follower(sight->ledger, row->run_id);
    if (published != NULL) {
        run_words_count(into, "Publish is off: run ", published->run_id, ", which went on from this one, is published.");
    } else if (publishing != NULL) {
        run_words_count(into, "Run ", publishing->run_id, ", which went on from this one, is publishing.");
    } else if (further != NULL) {
        run_words_count(into, "Run ", further->run_id, ", which went on from this one, is still at work. Publish waits for it.");
    } else if (follower != NULL) run_words_count(into, "Run ", follower->run_id, " went on from this one.");
    return published != NULL || publishing != NULL || further != NULL || follower != NULL;
}

void run_screen_say_chain(core_buf_t *into, const run_screen_sight *sight) {
    const run_ledger_row *row = row_of(sight);
    if (row == NULL || run_screen_shown_patch(sight)->what != RUN_SHOW_PATCH) return;
    const run_ledger_row *working = run_ledger_continued_by(sight->ledger, row->run_id);
    if (working != NULL) run_words_count(into, "Run ", working->run_id, " is still at work on this patch. Wait for it, or stop it first.");
    else if (say_later(into, sight, row)) return;
    else if (row->tries >= RUN_TRIES_MAX) {
        run_words_put(into, "Three tries were made from this patch. Finish it by hand, or start the issue again.");
    } else say_started(into, sight->ledger, row);
}

void run_screen_say_held(core_buf_t *into, const run_screen_sight *sight) {
    if (!run_screen_patch_writes(sight) || run_screen_patch_offers(sight)) return;
    const run_ledger_row *working = run_ledger_continued_by(sight->ledger, row_of(sight)->run_id);
    if (working == NULL) run_words_put(into, "No other try can start from this run. Copy your note if you still need it.");
    else run_words_count(into, "Run ", working->run_id, " is at work on this patch. A note can be sent when that run has ended.");
}

static void put_place(core_buf_t *json, const run_screen_sight *sight) {
    uint64_t run_id = run_screen_patch_writes(sight) ? row_of(sight)->run_id : 0u;
    run_words_count(json, "", run_id, "-");
    core_buf_put_u64(json, run_id == 0u ? 0u : run_ledger_pressed_after(sight->ledger, run_id));
}

static void put_path(core_buf_t *json, const run_screen_sight *sight) {
    run_words_put(json, "{\"@path\":\"/again/");
    put_place(json, sight);
    run_words_put(json, "\"}");
}

static void put_hash(core_buf_t *json, const uint8_t *hash) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < RUN_SHOW_HASH_BYTES; index++) {
        core_buf_put_char(json, digits[hash[index] >> AGAIN_NIBBLE_BITS]);
        core_buf_put_char(json, digits[hash[index] & AGAIN_NIBBLE_MASK]);
    }
}

static a2ui_view_rc_t put_json(const uiscreens_draw *draw, const char *key, const core_buf_t *json) {
    if (core_buf_overflow(json)) return A2UI_VIEW_OVERFLOW;
    return a2ui_view_prop_json(draw->out, draw->scratch, core_str_from_cstr(key), core_buf_str(json));
}

static a2ui_view_rc_t put_routes(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *json) {
    run_words_put(json, "[\"read\",\"");
    put_place(json, sight);
    run_words_put(json, "\"]");
    return put_json(draw, "routes", json);
}

static a2ui_view_rc_t put_open(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *json) {
    run_words_put(json, again_navigate);
    put_place(json, sight);
    run_words_put(json, "\",\"replace\":true}}}");
    return put_json(draw, "action", json);
}

static a2ui_view_rc_t put_check(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *json) {
    core_buf_truncate(json, 0);
    if (!run_screen_patch_offers(sight)) run_words_put(json, "[{\"condition\":false,\"message\":\"Another try cannot start now\"},");
    else core_buf_put_char(json, '[');
    run_words_put(json, "{\"condition\":{\"@call\":\"regex\",\"args\":{\"value\":");
    put_path(json, sight);
    run_words_put(json, ",\"pattern\":\"\\\\S\"}},\"message\":\"Write a note first\"}]");
    return put_json(draw, "@checks", json);
}

static a2ui_view_rc_t put_press(const uiscreens_draw *draw, const run_screen_sight *sight, core_buf_t *json) {
    a2ui_view_rc_t step_rc;
    const run_screen_patch *patch = run_screen_shown_patch(sight);
    run_words_count(json, "{\"event\":{\"name\":\"again\",\"context\":{\"run\":\"", patch == NULL ? 0u : patch->run_id, "\",\"patch\":\"");
    if (patch != NULL) put_hash(json, patch->hash);
    run_words_put(json, "\",\"note\":");
    put_path(json, sight);
    run_words_put(json, "}}}");
    step_rc = put_json(draw, "action", json);
    return step_rc == A2UI_VIEW_OK ? put_check(draw, sight, json) : step_rc;
}

a2ui_view_rc_t run_screen_put_again(const uiscreens_draw *draw, const run_screen_sight *sight, run_screen_live live) {
    char room[AGAIN_JSON_MAX];
    core_buf_t json;
    (void)core_buf_init(&json, room, sizeof room);
    if (live == RUN_SCREEN_LIVE_SWITCH) return put_routes(draw, sight, &json);
    if (live == RUN_SCREEN_LIVE_OPEN) return put_open(draw, sight, &json);
    if (live == RUN_SCREEN_LIVE_AGAIN) return put_press(draw, sight, &json);
    put_path(&json, sight);
    return put_json(draw, "value", &json);
}
