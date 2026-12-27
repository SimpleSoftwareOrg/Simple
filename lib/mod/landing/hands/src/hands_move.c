#include <stddef.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/mod/landing/hands/src/hands_part.h"

typedef struct move_word {
    const char *word;
    uint8_t code;
} move_word;

static const move_word wont[] = {
    {"elsewhere", LANDING_WONT_ELSEWHERE}, {"no-proof", LANDING_WONT_NO_PROOF}, {"cleared-reds", LANDING_WONT_CLEARED_REDS},
    {"not-what-was-read", LANDING_WONT_NOT_WHAT_WAS_READ}, {"yes-missing", LANDING_WONT_YES_MISSING},
    {"not-that-undoing", LANDING_WONT_NOT_THAT_UNDOING}, {"commit-lines", LANDING_WONT_COMMIT_LINES},
    {"order-text", LANDING_WONT_ORDER_TEXT}, {"judge-alone", LANDING_WONT_JUDGE_ALONE},
};

static const uint8_t results[] = {
    [LANDORDER_MOVED_MOVED] = LANDING_SAID_DONE, [LANDORDER_MOVED_WAS_DONE] = LANDING_SAID_WAS_DONE,
    [LANDORDER_MOVED_NOT_DONE] = LANDING_SAID_NOT_DONE, [LANDORDER_MOVED_MOVED_BY_OTHER] = LANDING_SAID_MOVED_BY_OTHER,
    [LANDORDER_MOVED_REFUSED] = LANDING_SAID_REFUSED, [LANDORDER_MOVED_STOP_THE_LINE] = LANDING_SAID_STOP_THE_LINE,
    [LANDORDER_MOVED_NOT_HERE] = LANDING_SAID_REFUSED,
};

static void put_yes(landorder_move *move, const hands_yes *yes, const hands_change *change, core_str_t commit) {
    landorder_agreement *row = &move->agreement[move->agreements];
    if (yes->seq == 0 || move->agreements >= LANDORDER_AGREEMENTS) return;
    row->agreement = (landorder_number){.change = change->change, .version = change->version};
    row->commit = commit;
    row->who = yes->person;
    row->kind = yes->kind;
    row->class = yes->class + 1u;
    row->settled = yes->settled.seq;
    row->cluster = yes->settled.cluster;
    row->epoch = yes->settled.epoch;
    row->run = yes->run.seq;
    row->run_cluster = yes->run.cluster;
    row->run_epoch = yes->run.epoch;
    move->agreements++;
}

static bool put_change(const hands_step *step, const landing_opened_row *one, uint32_t place) {
    const hands_change *change = hands_change_of(step->book, one->change);
    if (change == NULL || change->version != one->version || memcmp(change->commit, one->commit, sizeof one->commit) != 0) return false;
    core_str_t commit = hands_hex(step->scratch->names[place], one->commit, LANDING_ID_BYTES_LEAST);
    for (uint32_t index = 0; index < HANDS_YESES; index++) {
        put_yes(&step->scratch->order.content.move, &change->yeses[index], change, commit);
    }
    return true;
}

static bool put_changes(const hands_step *step, const landing_opened *event, ev_bytes tail) {
    if (event->changes > HANDS_STACK || tail.len != event->changes * sizeof(landing_opened_row)) return false;
    for (uint32_t index = 0; index < event->changes; index++) {
        landing_opened_row one;
        memcpy(&one, tail.bytes + index * sizeof one, sizeof one);
        if (one.takes_back != 0 || !put_change(step, &one, index)) return false;
    }
    return true;
}

static bool put_proof(const hands_step *step, const landing_opened *event, const hands_build *build) {
    landorder_move *move = &step->scratch->order.content.move;
    uint32_t bytes = 0;
    const unsigned char *answer = ev_view_blob(step->view, event->answer, &bytes);
    if (answer == NULL || !hands_build_order(build, step->scratch, &move->order)) return false;
    move->question = (core_str_t){build->question->text, build->question->text_bytes};
    move->answer = (core_str_t){(const char *)answer, bytes};
    return true;
}

static bool is_asked(const landing_opened *event, const hands_build *build) {
    if (build->question == NULL || build->project == NULL || event->id_bytes != LANDING_ID_BYTES_LEAST) return false;
    return memcmp(build->question->question, event->question, sizeof event->question) == 0;
}

bool hands_write_move(const hands_step *step, const landing_opened *event, ev_bytes tail, core_str_t *text) {
    hands_scratch *scratch = step->scratch;
    landorder_move *move = &scratch->order.content.move;
    hands_build build = {.question = hands_question_of(step->book, event->build), .project = hands_settings(step->view, event->project)};
    if (!is_asked(event, &build)) return false;
    memset(&scratch->order, 0, sizeof scratch->order);
    scratch->order.form = LANDORDER_FORM_MOVE;
    move->repository = core_str_from_cstr(build.project->repository);
    move->moves = event->line;
    move->old = hands_hex(scratch->from, event->from_commit, LANDING_ID_BYTES_LEAST);
    move->new = hands_hex(scratch->into, event->to_commit, LANDING_ID_BYTES_LEAST);
    move->writer = step->after->starts;
    return put_proof(step, event, &build) && put_changes(step, event, tail) && hands_write_order(scratch, text);
}

landing_said hands_said_of(const hands_order *row, uint8_t result) {
    return (landing_said){.order = row->order, .try = row->tries, .attempt = row->attempt, .program = LANDING_PROGRAM_MOVE,
                          .result = result, .id_bytes = row->id_bytes, .project = row->project};
}

static uint32_t change_in(const hands_order *row, core_str_t rest) {
    core_str_t name;
    core_str_t behind;
    core_str_t number;
    core_str_t version;
    uint64_t change = 0;
    if (!core_str_starts_with(rest, core_str_from_cstr("change ")) || !core_str_split_once(rest, core_str_from_cstr(": "), &name, &behind)) return 0;
    name = (core_str_t){name.ptr + sizeof "change", name.len - sizeof "change"};
    if (!core_str_split_once(name, core_str_from_cstr("."), &number, &version) || !core_parse_u64(number, &change)) return 0;
    for (uint32_t index = 0; index < row->count; index++) {
        if (row->named[index].change == change) return row->named[index].change;
    }
    return 0;
}

static bool take_refusal(const hands_order *row, core_str_t why, landing_said *event) {
    core_str_t word;
    core_str_t rest;
    if (!core_str_split_once(why, core_str_from_cstr(": "), &word, &rest)) return false;
    for (size_t index = 0; index < sizeof wont / sizeof wont[0]; index++) {
        if (!core_str_eq(word, core_str_from_cstr(wont[index].word))) continue;
        event->refusal = wont[index].code;
        event->change = change_in(row, rest);
        return true;
    }
    return false;
}

static bool take_place(const hands_order *row, const landorder_moved *moved, landing_said *event) {
    if (!hands_id(moved->commit, event->commit)) return false;
    if (!hands_is_set(event->commit)) return moved->landing == 0;
    event->newest_landing = moved->landing;
    if (memcmp(event->commit, row->to_commit, sizeof event->commit) == 0) memcpy(event->tree, row->to_tree, sizeof event->tree);
    return true;
}

static bool is_doubtful(const hands_order *row, const landorder_moved *moved, const landing_said *said) {
    bool lands = said->result == LANDING_SAID_DONE || said->result == LANDING_SAID_WAS_DONE;
    if (moved->result != LANDORDER_MOVED_NOT_DONE) return lands && !hands_is_set(said->commit);
    if (row->tries == 1) return memcmp(said->commit, row->to_commit, sizeof said->commit) == 0;
    if (core_str_starts_with(moved->why, core_str_from_cstr("git-lock: "))) return true;
    return !hands_is_set(said->commit) || memcmp(said->commit, row->from_commit, sizeof said->commit) != 0;
}

bool hands_tell_moved(const hands_step *step, const hands_order *row, const landing_run_over *event, const landorder_moved *moved) {
    if (moved->result == 0 || moved->result >= sizeof results) return false;
    landing_said said = hands_said_of(row, results[moved->result]);
    said.exit_code = event->exit_code;
    said.output_bytes = event->output_bytes;
    memcpy(said.output, event->output, sizeof said.output);
    if (!take_place(row, moved, &said) || is_doubtful(row, moved, &said)) return false;
    if (moved->result == LANDORDER_MOVED_REFUSED && !take_refusal(row, moved->why, &said)) return false;
    if (moved->result == LANDORDER_MOVED_NOT_HERE) said.refusal = LANDING_WONT_NOT_HERE;
    hands_say_said(step, &said);
    return true;
}
