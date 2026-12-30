#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/brief/brief.h"
#include "systems/factory_work/run/run_order/src/run_order_glue.h"

_Static_assert(RUN_CLONE_HEX == RUN_RESULT_HEX, "a base is one sha1 in hex");
_Static_assert(RUN_FOLLOW_HEX == RUN_CLONE_HEX, "a follow-up base is one sha1 in hex");
_Static_assert(RUN_OUTPUT_HASH_BYTES == RUN_RESULT_HASH_BYTES, "a patch hash is one sha256");
_Static_assert(RUN_FOLLOW_HASH_BYTES == RUN_OUTPUT_HASH_BYTES, "a follow-up patch hash is one sha256");
_Static_assert(LISTING_TITLE_MAX <= RUN_PUBLISH_TITLE_MAX, "a listed title fits the publish event");

static bool send_place(ev_out *out, const run_order_choice *choice) {
    run_place_set place = {.run_id = choice->run_id, .place = choice->place};
    return choice->place <= RUN_PLACE_FIRST || run_order_emit_place(out, &place);
}

static bool send_project(ev_out *out, const run_project_asked *named, const run_order_choice *choice) {
    run_project_set set = {.run_id = choice->run_id, .project = choice->project, .role = RUN_ROLE_BUILDING};
    if (named == NULL) return choice->project == RUN_PROJECT_FIRST || run_order_emit_project(out, &set);
    set.item = named->item;
    set.read_run = named->read_run;
    set.version = named->version;
    set.person = named->person;
    set.step_seq = named->step_seq;
    set.step_cluster = named->step_cluster;
    set.step_epoch = named->step_epoch;
    set.role = named->role;
    set.program = named->program;
    set.starter = named->starter;
    return run_order_emit_project(out, &set);
}

static void send_brief(ev_out *out, const run_project_asked *named, const run_order_choice *choice) {
    run_brief_wanted want = {.run_id = choice->run_id, .task_id = choice->run_id,
                             .wall_limit_ms = choice->wall_limit_ms, .issue = choice->issue};
    run_limits_set limits = {.run_id = choice->run_id, .wall_limit_ms = choice->wall_limit_ms, .steps = choice->steps};
    if (!send_project(out, named, choice) || !run_order_emit_limits(out, &limits) || !send_place(out, choice)) return;
    run_order_emit_brief(out, &want);
}

static void send_publish(const ev_view *view, const run_ledger_row *row, ev_out *out) {
    core_str_t title = run_ledger_title(row, run_issues_text(run_order_read_issues(view)));
    uint32_t title_bytes = title.len & UINT16_MAX;
    run_publish_wanted want = {.run_id = row->run_id, .issue = row->issue, .patch_bytes = row->patch_bytes,
                               .title_bytes = title_bytes & UINT16_MAX, .has_report = row->has_report};
    unsigned char *tail;
    memcpy(want.patch, row->patch, sizeof want.patch);
    memcpy(want.report, row->report, sizeof want.report);
    memcpy(want.base, row->base, sizeof want.base);
    tail = run_order_emit_publish(out, &want, title_bytes);
    if (tail == NULL) return;
    if (title_bytes > 0u) memcpy(tail, title.ptr, title_bytes);
    ev_commit(out);
}

static void send_small(ev_out *out, uint8_t verb, uint64_t run_id, uint64_t seq) {
    run_container_stop stop = {.run_id = run_id};
    run_discard_wanted discard = {.run_id = run_id};
    run_issues_wanted issues = {.ask_seq = seq};
    if (verb == RUN_VERB_STOP) run_order_emit_stop(out, &stop);
    if (verb == RUN_VERB_DISCARD) run_order_emit_discard(out, &discard);
    if (verb == RUN_VERB_ISSUES) run_order_emit_issues(out, &issues);
}

static bool needs_look(const run_order_ask *ask, const run_order_choice *choice) {
    if (choice->answer != RUN_ANSWER_TAKEN || ask->source != RUN_SOURCE_SCREEN) return false;
    return ask->verb == RUN_VERB_PUBLISH || (ask->verb == RUN_VERB_DISCARD && run_ledger_worth_a_look(choice->row));
}

static bool is_still(int64_t moved_us, int64_t now_us) {
    if (moved_us == 0 || moved_us > now_us) return true;
    return now_us >= RUN_SCREEN_LOOK_US && moved_us <= now_us - RUN_SCREEN_LOOK_US;
}

static bool is_unread(const run_view *screen, const run_order_ask *ask, const run_order_choice *choice, int64_t now_us) {
    if (!needs_look(ask, choice)) return false;
    if (screen == NULL || now_us <= 0 || !is_still(screen->patch.shown_us, now_us)) return true;
    return ask->verb == RUN_VERB_PUBLISH ? !run_screen_opened(screen, choice->row) : !run_screen_shows(screen, choice->row);
}

static bool is_held_back(const run_order_ask *ask, const run_order_choice *choice, bool listed) {
    if (ask->verb == RUN_VERB_RETRY) return true;
    if (ask->verb == RUN_VERB_DISCARD) return !run_ledger_worth_a_look(choice->row);
    return listed;
}

static bool is_moved(const ev_view *view, const ev_head *head, const run_order_ask *ask, const run_order_choice *choice) {
    const run_view *screen = run_order_read_screen(view);
    const run_ledger_book *ledger = run_order_read_ledger(view);
    const run_issues_book *issues = run_order_read_issues(view);
    bool listed = (ask->given & RUN_GIVEN_LISTED) != 0u;
    if (choice->answer != RUN_ANSWER_TAKEN || ask->source != RUN_SOURCE_SCREEN || !is_held_back(ask, choice, listed)) return false;
    if (ledger != NULL && !is_still(ledger->moved_us, head->time_us)) return true;
    if (screen != NULL && !is_still(screen->patch.shown_us, head->time_us)) return true;
    return listed && issues != NULL && !is_still(issues->moved_us, head->time_us);
}

static bool is_waiting(const ev_view *view, uint32_t project) {
    const project_book *projects = run_order_read_projects(view);
    const project_row *row;
    if (projects == NULL || projects->count == 0u) return false;
    row = project_find(projects, project);
    return row == NULL ? project != RUN_PROJECT_FIRST : !project_may_start(row);
}

static bool starts_anew(uint8_t verb) {
    return verb == RUN_VERB_START || verb == RUN_VERB_RETRY;
}

static bool is_not_free(const ev_view *view, const run_order_ask *ask, const run_order_choice *choice) {
    return starts_anew(ask->verb) && choice->answer == RUN_ANSWER_TAKEN && is_waiting(view, choice->project);
}

static void answer_ask(const ev_view *view, const ev_head *head, const run_order_ask *ask, ev_out *out) {
    run_order_choice choice = run_order_choose(run_order_read_ledger(view), ask, head->seq);
    run_answered answer = {.call_seq = ask->call_seq, .run_id = choice.run_id, .issue = choice.issue,
                           .verb = ask->verb, .source = ask->source, .answer = choice.answer};
    if (is_unread(run_order_read_screen(view), ask, &choice, head->time_us) || is_moved(view, head, ask, &choice)) {
        answer.answer = RUN_ANSWER_UNREAD;
    } else if (is_not_free(view, ask, &choice)) {
        answer.answer = RUN_ANSWER_REFUSED;
        answer.run_id = choice.row == NULL ? 0u : choice.row->run_id;
    }
    if (!run_order_emit_answered(out, &answer) || answer.answer != RUN_ANSWER_TAKEN) return;
    if (starts_anew(ask->verb)) send_brief(out, ask->named, &choice);
    else if (ask->verb == RUN_VERB_PUBLISH) send_publish(view, choice.row, out);
    else send_small(out, ask->verb, choice.run_id, head->seq);
}

void run_order_on_asked(const ev_view *view, const ev_head *head, const run_asked *event, ev_out *out) {
    run_order_ask ask = run_order_of_asked(event);
    answer_ask(view, head, &ask, out);
}

void run_order_on_start_asked(const ev_view *view, const ev_head *head, const run_start_asked *event, ev_out *out) {
    run_order_ask ask = run_order_of_start(event);
    answer_ask(view, head, &ask, out);
}

void run_order_on_project_asked(const ev_view *view, const ev_head *head, const run_project_asked *event, ev_out *out) {
    run_order_ask ask = run_order_of_project(event);
    answer_ask(view, head, &ask, out);
}

static bool patch_present(const ev_view *view, const run_ledger_row *row) {
    uint32_t bytes = 0;
    const unsigned char *found = ev_view_blob(view, row->patch, &bytes);
    return found != NULL && bytes == row->patch_bytes;
}

static bool note_shows(const ev_view *view) {
    uint32_t bytes = 0;
    const unsigned char *note = ev_view_tail(view, &bytes);
    return brief_note_ok((const char *)note, bytes);
}

static uint8_t again_held(const ev_view *view, const ev_head *head, const run_order_ask *ask, const run_order_choice *choice) {
    if (is_moved(view, head, ask, choice)) return RUN_ANSWER_UNREAD;
    if (!note_shows(view) || is_waiting(view, choice->project)) return RUN_ANSWER_REFUSED;
    return patch_present(view, choice->row) ? RUN_ANSWER_TAKEN : RUN_ANSWER_GONE;
}

static bool send_follows(const ev_view *view, const run_order_choice *choice, ev_out *out) {
    const run_ledger_row *row = choice->row;
    uint32_t note_bytes = 0;
    const unsigned char *note = ev_view_tail(view, &note_bytes);
    unsigned char *tail;
    run_follows follows = {.run_id = choice->run_id, .parent = row->run_id, .patch_bytes = row->patch_bytes,
                           .tries = core_at_most_u8(row->tries + 1u, UINT8_MAX)};
    if (note == NULL || note_bytes == 0u || note_bytes > RUN_NOTE_MAX) return false;
    follows.note_bytes = core_at_most_u16(note_bytes, RUN_NOTE_MAX);
    memcpy(follows.base, row->base, sizeof follows.base);
    memcpy(follows.patch, row->patch, sizeof follows.patch);
    tail = run_order_emit_follows(out, &follows, note_bytes);
    if (tail == NULL) return false;
    memcpy(tail, note, note_bytes);
    ev_commit(out);
    return true;
}

void run_order_on_again_asked(const ev_view *view, const ev_head *head, const run_again_asked *event, ev_out *out) {
    run_order_choice choice = run_order_choose_again(run_order_read_ledger(view), event, head->seq);
    run_answered answer = {.call_seq = event->call_seq, .run_id = choice.run_id, .issue = choice.issue,
                           .verb = RUN_VERB_RETRY, .source = event->source, .answer = choice.answer};
    run_order_ask ask = {.run_id = event->run_id, .verb = RUN_VERB_RETRY, .source = event->source};
    if (choice.answer == RUN_ANSWER_TAKEN) answer.answer = again_held(view, head, &ask, &choice);
    if (choice.answer == RUN_ANSWER_TAKEN && answer.answer != RUN_ANSWER_TAKEN) answer.run_id = event->run_id;
    if (!run_order_emit_answered(out, &answer) || answer.answer != RUN_ANSWER_TAKEN) return;
    if (send_follows(view, &choice, out)) send_brief(out, NULL, &choice);
}

void run_order_on_agent_read(const ev_view *view, const ev_head *head, const run_agent_read *event, ev_out *out) {
    const run_ledger_row *row = run_ledger_find(run_order_read_ledger(view), event->run_id);
    run_container_stop stop = {.run_id = event->run_id};
    run_limits_reached reached = {.run_id = event->run_id, .limit = RUN_LIMIT_STEPS};
    (void)head;
    if (!run_order_over(row, event->tally.steps)) return;
    reached.most = row->step_limit;
    if (run_order_emit_reached(out, &reached)) run_order_emit_stop(out, &stop);
}

void run_order_on_pull_seen(const ev_view *view, const ev_head *head, const run_pull_seen *event, ev_out *out) {
    const run_ledger_row *row = run_ledger_find(run_order_read_ledger(view), event->run_id);
    run_discard_wanted discard = {.run_id = event->run_id};
    (void)head;
    if (run_order_frees(row, event)) run_order_emit_discard(out, &discard);
}
