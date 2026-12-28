#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/factory_work/run/run_look/run_screen_page.h"
#include "systems/factory_work/run/run_look/src/run_screen_data.h"
#include "systems/factory_work/run/run_say/run_say.h"

enum { RUN_SCREEN_CHILDREN_MAX = 9 };

typedef struct run_screen_children {
    core_str_t names[RUN_SCREEN_CHILDREN_MAX];
    size_t count;
    size_t offered;
} run_screen_children;

typedef struct run_screen_spoken {
    bool result;
    bool pull;
    bool why;
    bool answer;
    bool chain;
    bool held;
    bool guard;
} run_screen_spoken;

static void add(run_screen_children *list, const char *name, bool wanted) {
    list->offered++;
    if (!wanted || list->offered > RUN_SCREEN_CHILDREN_MAX) return;
    list->names[list->count] = core_str_from_cstr(name);
    list->count++;
}

static bool is_said(core_buf_t *words) {
    bool said = core_buf_len(words) > 0u;
    core_buf_truncate(words, 0);
    return said;
}

static run_screen_spoken spoken_of(const uiscreens_draw *draw, const run_screen_sight *sight) {
    run_screen_spoken spoken;
    core_buf_t words;
    (void)core_buf_init(&words, (char *)draw->scratch->wire.room, RUN_SCREEN_WORDS_MAX);
    run_screen_say_result(&words, sight);
    spoken.result = is_said(&words);
    run_screen_say_pull(&words, sight);
    spoken.pull = is_said(&words);
    run_screen_say_why(&words, sight);
    spoken.why = is_said(&words);
    run_screen_say_answer(&words, sight);
    spoken.answer = is_said(&words);
    run_screen_say_chain(&words, sight);
    spoken.chain = is_said(&words);
    run_screen_say_held(&words, sight);
    spoken.held = is_said(&words);
    run_screen_say_guard(&words, sight);
    spoken.guard = is_said(&words);
    return spoken;
}

static void patch_children(run_screen_children *list, const run_screen_sight *sight) {
    if (run_screen_shown_patch(sight) == NULL) return;
    add(list, "patch_title", true);
    add(list, run_screen_patch_writes(sight) ? "patch_top" : "patch_lines", true);
    add(list, "run_log_area", true);
    add(list, run_screen_patch_writes(sight) ? "patch_low" : "patch_end", run_screen_patch_kept(sight));
}

static bool refused_on(const run_screen_sight *sight, uint64_t run_id) {
    const run_view *screen = sight->screen;
    if (run_screen_says_again(sight)) return screen->again_run == run_id;
    if (screen->verb != RUN_VERB_PUBLISH || screen->answer != RUN_ANSWER_BUSY) return screen->refused_run == run_id;
    const run_ledger_row *later = run_ledger_find(sight->ledger, screen->refused_run);
    return later != NULL && run_ledger_went_on_from(sight->ledger, later, run_id);
}

static bool refused_here(const run_screen_sight *sight) {
    const run_screen_patch *patch = run_screen_shown_patch(sight);
    if (patch == NULL) return false;
    if (sight->screen->verb == RUN_VERB_START || sight->screen->verb == RUN_VERB_ISSUES) return true;
    return refused_on(sight, patch->run_id);
}

static bool is_open(const run_screen_patch *patch, uint8_t what) {
    return patch != NULL && patch->what == what;
}

static void log_children(run_screen_children *list, const run_screen_sight *sight, const run_screen_spoken *spoken) {
    add(list, "patch_buttons", true);
    add(list, "patch_facts", true);
    add(list, "patch_note", run_screen_patch_noted(sight));
    add(list, "run_answer", spoken->answer && refused_here(sight));
}

static void line_children(run_screen_children *list, const run_screen_sight *sight, const run_screen_spoken *spoken) {
    if (run_screen_shown_patch(sight) == NULL) return;
    if (is_open(run_screen_shown_patch(sight), RUN_SHOW_LOG)) {
        log_children(list, sight, spoken);
        return;
    }
    add(list, "patch_name", run_screen_patch_named(sight));
    add(list, "patch_facts", true);
    add(list, "patch_chain", spoken->chain);
    add(list, "patch_note", run_screen_patch_noted(sight));
    add(list, "patch_guard", spoken->guard);
    add(list, "patch_words", run_screen_shown_patch(sight)->what == RUN_SHOW_PATCH);
    add(list, "run_answer", spoken->answer && refused_here(sight));
    add(list, "patch_buttons", true);
}

static void note_children(run_screen_children *list, const run_screen_sight *sight, const run_screen_spoken *spoken) {
    add(list, "patch_field", true);
    add(list, "patch_refused", spoken->answer && run_screen_says_again(sight) && refused_here(sight));
    add(list, "patch_held", spoken->held);
    add(list, "patch_warn", true);
    add(list, "patch_does", true);
}

static void part_children(run_screen_children *list, const run_screen_sight *sight) {
    const run_screen_patch *patch = run_screen_shown_patch(sight);
    bool many = patch != NULL && patch->parts > 1u;
    bool said = is_open(patch, RUN_SHOW_SAID);
    bool note = is_open(patch, RUN_SHOW_NOTE);
    const run_ledger_row *row = patch == NULL ? NULL : run_ledger_find(sight->ledger, patch->run_id);
    if (is_open(patch, RUN_SHOW_LOG)) {
        add(list, "patch_close", true);
        add(list, "patch_stop", run_ledger_can(row, RUN_VERB_STOP));
        return;
    }
    add(list, "patch_back", many);
    add(list, "patch_next", many);
    add(list, "patch_show", (said || note) && run_ledger_has_patch(row));
    add(list, "patch_said", !said && run_ledger_has_words(row));
    add(list, "patch_memo", !note && row != NULL && row->parent != 0u);
    add(list, "patch_open", run_screen_patch_offers(sight));
    add(list, "patch_close", true);
}

static void end_children(run_screen_children *list, const run_screen_sight *sight) {
    add(list, "patch_publish", run_screen_patch_publish(sight));
    add(list, "patch_discard", true);
}

static void disk_children(run_screen_children *list, const run_screen_sight *sight) {
    disk_page_parts has = run_screen_disk_parts(sight);
    add(list, "disk_head", true);
    add(list, "disk_state", true);
    add(list, "disk_places", has.places);
    add(list, "disk_note", has.note);
    add(list, "disk_largest_title", has.folders);
    add(list, "disk_largest", has.folders);
    add(list, "disk_garbage", has.watched);
    add(list, "disk_rows", has.garbage);
}

static uint8_t tone_of_free(const uiscreens_draw *draw, const run_screen_sight *sight) {
    core_buf_t words;
    (void)core_buf_init(&words, (char *)draw->scratch->wire.room, RUN_SCREEN_WORDS_MAX);
    return run_screen_say_free(&words, sight);
}

static const char *free_variant(uint8_t tone) {
    if (tone == DISK_PAGE_TONE_ERROR) return "error";
    return tone == DISK_PAGE_TONE_WARNING ? "warning" : "default";
}

static a2ui_view_rc_t put_log(const uiscreens_draw *draw, const run_screen_patch *patch) {
    bool coloured = patch != NULL && patch->what == RUN_SHOW_PATCH;
    bool whole = patch != NULL && patch->what != RUN_SHOW_LOG;
    a2ui_view_rc_t step_rc = a2ui_view_prop_json(draw->out, draw->scratch, core_str_from_cstr("maxLines"), core_str_from_cstr(whole ? "0" : "40"));
    if (step_rc != A2UI_VIEW_OK) return step_rc;
    step_rc = a2ui_view_prop_json(draw->out, draw->scratch, core_str_from_cstr("followTail"), core_str_from_cstr(whole ? "false" : "true"));
    if (step_rc != A2UI_VIEW_OK) return step_rc;
    return a2ui_view_prop_json(draw->out, draw->scratch, core_str_from_cstr("diff"), core_str_from_cstr(coloured ? "true" : "false"));
}

static void page_children(run_screen_children *list, const run_screen_sight *sight, bool answered) {
    bool idle = run_screen_row(sight) == NULL;
    if (run_screen_shown_disk(sight)) {
        add(list, "disk_card", true);
        return;
    }
    if (run_screen_shown_patch(sight) != NULL) {
        add(list, "patch_card", true);
        return;
    }
    add(list, "run_other", !idle && run_ledger_beside(sight->ledger) != NULL);
    add(list, "run_card", !idle);
    add(list, "run_head", true);
    add(list, "run_form", !run_screen_full(sight));
    add(list, "run_listing", true);
    add(list, "run_lists", !run_screen_full(sight) || run_screen_earlier(sight) > 0u);
    add(list, "run_answer", idle && answered);
}

static void lists_children(run_screen_children *list, const run_screen_sight *sight) {
    add(list, "run_issues", !run_screen_full(sight));
    add(list, "run_earlier", run_screen_earlier(sight) > 0u);
}

static bool is_first_at_once(const run_screen_sight *sight, const run_ledger_row *row) {
    if (run_screen_can(sight, RUN_VERB_PUBLISH) || run_ledger_has_patch(row) || run_ledger_has_words(row)) return false;
    return run_screen_can(sight, RUN_VERB_RETRY) || run_screen_can(sight, RUN_VERB_DISCARD);
}

static void button_children(run_screen_children *list, const run_screen_sight *sight) {
    const run_ledger_row *row = run_screen_row(sight);
    bool stops = run_screen_can(sight, RUN_VERB_STOP) || run_screen_stopping(sight);
    add(list, "run_stop", stops);
    add(list, "run_stopped", !stops && is_first_at_once(sight, row));
    add(list, "run_publish", run_screen_can(sight, RUN_VERB_PUBLISH));
    add(list, "run_show", run_ledger_has_patch(row));
    add(list, "run_said", run_ledger_has_words(row));
    add(list, "run_memo", row != NULL && row->parent != 0u);
    add(list, "run_retry", run_screen_can(sight, RUN_VERB_RETRY));
    add(list, "run_drop", run_ledger_worth_a_look(row));
    add(list, "run_discard", run_screen_can(sight, RUN_VERB_DISCARD) && !run_ledger_worth_a_look(row));
}

static bool has_buttons(const run_screen_sight *sight) {
    run_screen_children list = {.count = 0};
    button_children(&list, sight);
    return list.count > 0u;
}

static void run_children(run_screen_children *list, const run_screen_spoken *spoken, bool buttons) {
    add(list, "run_status", true);
    add(list, "run_buttons", buttons);
    add(list, "run_spent", true);
    add(list, "run_answer", spoken->answer);
    add(list, "run_result", spoken->result);
    add(list, "run_pull", spoken->pull);
    add(list, "run_why", spoken->why);
    add(list, "run_body", true);
}

static const char *tone_of_ready(const run_ledger_row *row) {
    return row->stage == RUN_STAGE_PUBLISH || run_ledger_unfinished(row) != RUN_ENDING_NONE ? "warning" : "success";
}

static const char *tone_of(const run_ledger_row *row) {
    uint8_t ending = run_ledger_ending(row);
    if (row == NULL) return "default";
    if (ending == RUN_ENDING_STOPPED || ending == RUN_ENDING_EMPTY) return "warning";
    if (row->phase == RUN_PHASE_FAILED) return "error";
    if (row->phase == RUN_PHASE_PUBLISHED) return "success";
    if (row->phase != RUN_PHASE_READY) return "default";
    if (ending != RUN_ENDING_NONE) return "error";
    if (row->refused != 0u) return "error";
    return tone_of_ready(row);
}

static a2ui_view_rc_t put_variant(const uiscreens_draw *draw, const char *name) {
    return a2ui_view_prop_str(draw->out, draw->scratch, core_str_from_cstr("variant"), core_str_from_cstr(name));
}

static a2ui_view_rc_t put_weight(const uiscreens_draw *draw, bool active) {
    return a2ui_view_prop_json(draw->out, draw->scratch, core_str_from_cstr("weight"), core_str_from_cstr(active ? "4" : "2"));
}

static const char *publish_variant(const run_screen_sight *sight) {
    const run_screen_patch *patch = run_screen_shown_patch(sight);
    const run_ledger_row *row = patch == NULL ? run_screen_row(sight) : run_ledger_find(sight->ledger, patch->run_id);
    return run_ledger_unfinished(row) == RUN_ENDING_NONE ? "primary" : "default";
}

static void body_children(run_screen_children *list, const run_ledger_row *row) {
    add(list, "run_log_area", true);
    add(list, "run_side", row != NULL && row->files != 0u);
}

static a2ui_view_rc_t put_list(const uiscreens_draw *draw, const run_screen_children *list) {
    if (list->offered > RUN_SCREEN_CHILDREN_MAX) return A2UI_VIEW_OVERFLOW;
    return a2ui_view_prop_children(draw->out, draw->scratch, list->names, list->count);
}

static void side_children(run_screen_children *list, const run_screen_sight *sight, const run_screen_spoken *spoken, run_screen_live live) {
    if (live == RUN_SCREEN_LIVE_PATCH) patch_children(list, sight);
    if (live == RUN_SCREEN_LIVE_LINES) line_children(list, sight, spoken);
    if (live == RUN_SCREEN_LIVE_NOTE) note_children(list, sight, spoken);
    if (live == RUN_SCREEN_LIVE_PARTS) part_children(list, sight);
    if (live == RUN_SCREEN_LIVE_END) end_children(list, sight);
}

static a2ui_view_rc_t put_children(const uiscreens_draw *draw, const run_screen_sight *sight, run_screen_live live) {
    run_screen_spoken spoken = spoken_of(draw, sight);
    run_screen_children list = {.count = 0};
    side_children(&list, sight, &spoken, live);
    if (live == RUN_SCREEN_LIVE_PAGE) page_children(&list, sight, spoken.answer);
    if (live == RUN_SCREEN_LIVE_LISTS) lists_children(&list, sight);
    if (live == RUN_SCREEN_LIVE_RUN) run_children(&list, &spoken, has_buttons(sight));
    if (live == RUN_SCREEN_LIVE_BUTTONS) button_children(&list, sight);
    if (live == RUN_SCREEN_LIVE_BODY) body_children(&list, run_screen_row(sight));
    return put_list(draw, &list);
}

static a2ui_view_rc_t put_disk(const uiscreens_draw *draw, const run_screen_sight *sight) {
    run_screen_children list = {.count = 0};
    disk_children(&list, sight);
    return put_list(draw, &list);
}

static a2ui_view_rc_t put_head(const uiscreens_draw *draw, const run_screen_sight *sight) {
    run_screen_children list = {.count = 0};
    add(&list, "run_title", true);
    add(&list, "run_free", tone_of_free(draw, sight) != DISK_PAGE_TONE_NONE);
    add(&list, "run_disks", true);
    return put_list(draw, &list);
}

static a2ui_view_rc_t put_end(const uiscreens_draw *draw, const run_screen_sight *sight) {
    const char *side = run_screen_patch_publish(sight) ? "spaceBetween" : "end";
    a2ui_view_rc_t step_rc = a2ui_view_prop_str(draw->out, draw->scratch, core_str_from_cstr("justify"), core_str_from_cstr(side));
    return step_rc == A2UI_VIEW_OK ? put_children(draw, sight, RUN_SCREEN_LIVE_END) : step_rc;
}

static a2ui_view_rc_t put_tone(const uiscreens_draw *draw, const run_screen_sight *sight, run_screen_live live) {
    const run_ledger_row *row = run_screen_row(sight);
    if (live == RUN_SCREEN_LIVE_FREE) return put_variant(draw, free_variant(tone_of_free(draw, sight)));
    if (live == RUN_SCREEN_LIVE_TONE) return put_variant(draw, tone_of(row));
    if (live == RUN_SCREEN_LIVE_PUBLISH) return put_variant(draw, publish_variant(sight));
    return put_variant(draw, run_ledger_can(row, RUN_VERB_PUBLISH) ? "default" : "primary");
}

bool run_screen_in_front(const run_screen_sight *sight) {
    if (sight == NULL || sight->front == NULL) return false;
    return run_screen_shown_patch(sight) == NULL && !run_screen_shown_disk(sight);
}

static a2ui_view_rc_t put_root(const uiscreens_draw *draw, const run_screen_sight *sight) {
    const char *child = run_screen_in_front(sight) ? sight->front : "run_page";
    return a2ui_view_prop_str(draw->out, draw->scratch, core_str_from_cstr("child"), core_str_from_cstr(child));
}

static bool is_again(run_screen_live live) {
    return live == RUN_SCREEN_LIVE_SWITCH || live == RUN_SCREEN_LIVE_FIELD || live == RUN_SCREEN_LIVE_AGAIN || live == RUN_SCREEN_LIVE_OPEN;
}

static bool is_tone(run_screen_live live) {
    return live == RUN_SCREEN_LIVE_FREE || live == RUN_SCREEN_LIVE_TONE || live == RUN_SCREEN_LIVE_PUBLISH || live == RUN_SCREEN_LIVE_START;
}

a2ui_view_rc_t run_screen_put_live(const uiscreens_draw *draw, const run_screen_sight *sight, run_screen_live live) {
    if (live == RUN_SCREEN_LIVE_ROOT) return put_root(draw, sight);
    if (is_tone(live)) return put_tone(draw, sight, live);
    if (is_again(live)) return run_screen_put_again(draw, sight, live);
    if (live == RUN_SCREEN_LIVE_CARD) return put_weight(draw, run_screen_full(sight));
    if (live == RUN_SCREEN_LIVE_HEAD) return put_head(draw, sight);
    if (live == RUN_SCREEN_LIVE_DISK) return put_disk(draw, sight);
    if (live == RUN_SCREEN_LIVE_END) return put_end(draw, sight);
    if (live == RUN_SCREEN_LIVE_LOG) return put_log(draw, run_screen_shown_patch(sight));
    return put_children(draw, sight, live);
}
