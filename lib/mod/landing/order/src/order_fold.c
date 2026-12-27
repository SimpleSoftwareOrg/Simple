#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/order/src/order_part.h"

enum { MS_IN_S = 1000 };

static order_line *line_or_new(order_book *book, uint32_t project) {
    order_line *line = order_line_row(book, project);
    for (uint32_t index = 0; index < ORDER_PROJECTS && line == NULL; index++) {
        if (book->lines[index].project == 0) line = &book->lines[index];
    }
    return line;
}

static order_change *place_for(order_book *book, uint32_t change) {
    order_change *place = order_change_row(book, change);
    for (uint32_t index = 0; index < ORDER_CHANGES && place == NULL; index++) {
        if (book->changes[index].change == 0) place = &book->changes[index];
    }
    return place;
}

void order_book_on_offered(order_book *book, const ev_head *head, const landing_offered *event) {
    (void)head;
    order_change *row = place_for(book, event->change);
    if (row == NULL) return;
    *row = (order_change){.change = event->change, .version = event->version, .project = event->project};
}

static order_change *version_of(order_book *book, uint32_t change, uint32_t version) {
    order_change *row = order_change_row(book, change);
    return row != NULL && row->version == version ? row : NULL;
}

void order_book_on_joined(order_book *book, const ev_head *head, const landing_joined *event) {
    (void)head;
    order_change *row = version_of(book, event->change, event->version);
    if (row == NULL) return;
    row->seat = event->seat;
    row->class = event->class;
}

void order_book_on_held(order_book *book, const ev_head *head, const landing_held *event) {
    (void)head;
    order_change *row = version_of(book, event->change, event->version);
    if (row == NULL) return;
    row->held = event->why;
    if (event->why == LANDING_HELD_NO_ANSWER) row->seat = 0;
}

void order_book_on_left(order_book *book, const ev_head *head, const landing_left *event) {
    (void)head;
    order_change *row = version_of(book, event->change, event->version);
    if (row == NULL) return;
    order_line *line = order_line_row(book, row->project);
    bool lost = event->why == LANDING_LEFT_NO_ANSWER || event->why == LANDING_LEFT_NO_MOVE;
    if (lost && line != NULL && line->lost < UINT8_MAX) line->lost++;
    memset(row, 0, sizeof *row);
}

static void wait_for(order_try *now, const ev_head *head, uint32_t seconds) {
    now->wait_s = seconds;
    now->until_s = clockwake_end(head->time_us, seconds);
}

void order_book_on_fit_wanted(order_book *book, const ev_head *head, const landing_fit_wanted *event, ev_bytes tail) {
    landing_fit_row one;
    if (event->what != LANDING_FIT_COMMITS || event->changes != 1 || tail.len < sizeof one) return;
    memcpy(&one, tail.bytes, sizeof one);
    const order_change *row = version_of(book, one.change, one.version);
    order_line *line = row == NULL ? NULL : order_line_row(book, row->project);
    if (line == NULL || line->now.stage != ORDER_COMMITS || line->now.change != one.change) return;
    if (line->now.out != 0 && line->now.failures < UINT8_MAX) line->now.failures++;
    line->now.wanted = head->seq;
    line->now.out = 1;
    wait_for(&line->now, head, ORDER_FIT_MOST_S);
}

static void pause(order_try *now, const ev_head *head, uint8_t *count) {
    now->out = 0;
    if (*count < UINT8_MAX) *count += 1;
    wait_for(now, head, order_wait_s(*count));
}

static void end_wait(order_try *now) {
    now->until_s = 0;
    now->wait_s = 0;
}

static void next_stage(order_try *now, order_stage stage) {
    now->stage = stage & UINT8_MAX;
    now->out = 0;
    now->failures = 0;
    end_wait(now);
}

static bool is_usable(uint8_t result) {
    return result != LANDING_FITTED_NOT_KNOWN && result != LANDING_FITTED_LATEST_NOT_HERE;
}

static void note_latest(order_line *line, const landing_fitted *event) {
    if (event->on_landing != line->landing || event->result == LANDING_FITTED_NOT_KNOWN) return;
    line->misses_latest = event->result == LANDING_FITTED_LATEST_NOT_HERE ? 1 : 0;
}

static void take_commit(order_try *now, const ev_head *head, const landing_fitted *event) {
    bool same = memcmp(event->tree, now->tree, sizeof now->tree) == 0;
    if (event->result != LANDING_FITTED_FITS || !same) {
        if (is_usable(event->result)) now->others_answer = 1;
        pause(now, head, &now->failures);
        return;
    }
    memcpy(now->commit, event->commit, sizeof now->commit);
    next_stage(now, ORDER_HOSTED);
}

static void hear_a_witness(order_try *now) {
    if (now->stage != ORDER_COMMITS || now->failures == 0 || now->others_answer != 0) return;
    now->others_answer = 1;
    now->failures = 0;
    if (now->out == 0) end_wait(now);
}

void order_book_on_fitted(order_book *book, const ev_head *head, const landing_fitted *event) {
    order_line *line = order_line_of_wanted(book, event->wanted);
    if (line != NULL) {
        note_latest(line, event);
        take_commit(&line->now, head, event);
        return;
    }
    order_change *row = version_of(book, event->change, event->version);
    line = row == NULL ? NULL : order_line_row(book, row->project);
    if (line == NULL) return;
    note_latest(line, event);
    if (is_usable(event->result)) hear_a_witness(&line->now);
    if (event->result != LANDING_FITTED_FITS || event->steps != 1) return;
    if (event->wanted <= line->since || event->on_landing != line->landing) return;
    row->tried = event->wanted;
    row->guard = event->protected;
    memcpy(row->tree, event->tree, sizeof row->tree);
}

void order_book_on_check_named(order_book *book, const ev_head *head, const landing_check_named *event) {
    (void)head;
    order_check *oldest = &book->checks[0];
    for (uint32_t index = 1; index < ORDER_CHECKS; index++) {
        if (book->checks[index].check < oldest->check) oldest = &book->checks[index];
    }
    *oldest = (order_check){.key = event->key, .check = event->check, .project = event->project};
    if (event->check > book->newest_check) book->newest_check = event->check;
}

static void begin(order_line *line, const ev_head *head, const landing_asked *event) {
    memset(&line->now, 0, sizeof line->now);
    line->now.began = head->seq;
    line->now.change = event->change;
    line->now.version = event->version;
    memcpy(line->now.tree, event->tree, sizeof line->now.tree);
}

static uint8_t stage_of(uint8_t form) {
    if (form == LANDING_FORM_HOSTED) return ORDER_HOSTED;
    return form == LANDING_FORM_LIST ? ORDER_LISTS : ORDER_BUILDS;
}

static void keep_question(order_try *now, const landing_asked *event, ev_bytes tail) {
    memcpy(now->question, event->question, sizeof now->question);
    now->text_bytes = tail.len;
    if (tail.len != 0) memcpy(now->text, tail.bytes, tail.len);
}

static bool is_no_try(const landing_asked *event, ev_bytes tail) {
    return event->use != LANDING_USE_LATEST || event->change == 0 || tail.len > LANDING_QUESTION_BYTES_MOST;
}

void order_book_on_asked(order_book *book, const ev_head *head, const landing_asked *event, ev_bytes tail) {
    order_line *line = order_line_row(book, event->project);
    bool lists = event->form == LANDING_FORM_LIST;
    if (event->build > book->newest_build) book->newest_build = event->build;
    if (line == NULL || is_no_try(event, tail)) return;
    if (lists && (event->why == LANDING_ASKS_ALONE || line->now.change != event->change)) begin(line, head, event);
    order_try *now = &line->now;
    now->stage = stage_of(event->form);
    now->out = 1;
    now->build = event->build;
    wait_for(now, head, event->limit_ms / MS_IN_S + ORDER_BUILD_SPARE_S);
    memcpy(now->key, event->key, sizeof now->key);
    if (event->form == LANDING_FORM_GREEN) keep_question(now, event, tail);
}

void order_book_on_listed(order_book *book, const ev_head *head, const landing_listed *event) {
    (void)head;
    order_line *line = order_line_of_build(book, event->build);
    if (line == NULL || line->now.stage != ORDER_LISTS) return;
    next_stage(&line->now, ORDER_BUILDS);
    line->now.unproven = event->count == 0 ? 1 : 0;
}

static void keep_proof(order_try *now, const landing_told *event) {
    memcpy(now->answer, event->answer, sizeof now->answer);
    now->answer_bytes = event->answer_bytes;
    now->proven = event->build;
}

void order_book_on_told(order_book *book, const ev_head *head, const landing_told *event) {
    order_line *line = order_line_of_build(book, event->build);
    if (line == NULL || event->late != 0) return;
    if (line->now.stage != ORDER_HOSTED) keep_proof(&line->now, event);
    if (event->verdict == LANDING_VERDICT_GREEN) {
        next_stage(&line->now, line->now.stage == ORDER_HOSTED ? ORDER_MOVES : ORDER_COMMITS);
        return;
    }
    if (event->verdict == LANDING_VERDICT_NOT_PROVEN) line->now.unproven = order_reason_is_of_the_change(event->reason) ? 1 : 0;
    pause(&line->now, head, &line->now.failures);
}

void order_book_on_dropped(order_book *book, const ev_head *head, const landing_dropped *event) {
    (void)head;
    order_line *line = order_line_of_build(book, event->build);
    if (line != NULL) memset(&line->now, 0, sizeof line->now);
}

void order_book_on_opened(order_book *book, const ev_head *head, const landing_opened *event, ev_bytes tail) {
    landing_opened_row one;
    order_line *line = order_line_row(book, event->project);
    if (event->attempt > book->newest_attempt) book->newest_attempt = event->attempt;
    if (line == NULL || event->line != LANDING_LINE_LATEST || tail.len < sizeof one) return;
    memcpy(&one, tail.bytes, sizeof one);
    next_stage(&line->now, ORDER_MOVES);
    line->now.change = one.change;
    line->now.version = one.version;
    line->now.landing = event->landing;
    memcpy(line->now.commit, event->to_commit, sizeof line->now.commit);
    memcpy(line->now.tree, event->to_tree, sizeof line->now.tree);
    line->now.wanted = head->seq;
    line->now.out = 1;
}

static bool ends_without(uint8_t result) {
    return result >= LANDING_SAID_REFUSED && result <= LANDING_SAID_STOP_THE_LINE;
}

void order_book_on_said(order_book *book, const ev_head *head, const landing_said *event) {
    order_line *line = order_line_of_wanted(book, event->order);
    if (line == NULL || line->now.stage != ORDER_MOVES || !ends_without(event->result)) return;
    line->now.wanted = 0;
    if (event->result == LANDING_SAID_REFUSED && event->change == 0) line->now.moves = ORDER_MOVES_MOST;
    pause(&line->now, head, &line->now.moves);
}

typedef struct place {
    const uint8_t *commit;
    const uint8_t *tree;
    uint32_t landing;
    uint8_t id_bytes;
} place;

static void take_place(order_line *line, const ev_head *head, const place *stands) {
    line->since = head->seq;
    line->misses_latest = 0;
    line->landing = stands->landing;
    line->id_bytes = stands->id_bytes;
    memcpy(line->commit, stands->commit, sizeof line->commit);
    memcpy(line->tree, stands->tree, sizeof line->tree);
}

void order_book_on_landed(order_book *book, const ev_head *head, const landing_landed *event) {
    order_line *line = order_line_row(book, event->project);
    if (line == NULL) return;
    order_change *row = order_change_row(book, line->now.change);
    if (row != NULL && line->now.wanted == event->opened) memset(row, 0, sizeof *row);
    place stands = {.commit = event->commit, .tree = event->tree, .landing = event->landing, .id_bytes = event->id_bytes};
    if (event->landing > line->landing) take_place(line, head, &stands);
    line->lost = 0;
    memset(&line->now, 0, sizeof line->now);
}

void order_book_on_moved_outside(order_book *book, const ev_head *head, const landing_moved_outside *event) {
    order_line *line = line_or_new(book, event->project);
    if (event->line != LANDING_LINE_LATEST || line == NULL) return;
    line->project = event->project;
    place stands = {.commit = event->commit, .tree = event->tree, .landing = event->landing, .id_bytes = event->id_bytes};
    take_place(line, head, &stands);
}

void order_book_on_door(order_book *book, const ev_head *head, const landing_door *event) {
    order_line *line = order_line_row(book, event->project);
    if (line == NULL || event->reason >= ORDER_DOOR_BITS) return;
    uint32_t bit = (uint32_t)1 << event->reason;
    if (event->state == LANDING_DOOR_BEGINS) {
        line->doors |= bit;
        if (event->reason == LANDING_REASON_NO_SETTINGS) line->gap_s = clockwake_end(head->time_us, ORDER_WAIT_MOST_S);
        return;
    }
    line->doors &= ~bit;
    if (event->wish == 0) return;
    line->lost = 0;
    if (line->now.out != 0) return;
    line->now.failures = 0;
    line->now.moves = 0;
}

void order_book_on_clock_tick(order_book *book, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    book->wake_s = 0;
}

void order_book_on_clock_wake(order_book *book, const ev_head *head, const clock_wake *event) {
    (void)head;
    book->wake_s = clockwake_fold(book->wake_s, event);
}

void order_book_on_started(order_book *book, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    book->wake_s = 0;
}
