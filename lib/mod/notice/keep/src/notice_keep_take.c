#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/notice/keep/src/keep_glue.h"
#include "lib/mod/notice/keep/src/notice_keep_inner.h"

typedef struct entry_wish {
    const notice_raise *raise;
    ev_bytes tail;
    uint32_t held_most;
    uint8_t level;
    uint8_t first;
    bool again;
} entry_wish;

static const char full_title[] = "The list of notices is full";
static const char full_words[] = "New entries are refused until some of the open ones are answered or over.";

static void emit_kept(ev_out *out, const notice_kept *kept, ev_bytes tail) {
    unsigned char *room = keep_emit_kept(out, kept, tail.len);
    if (room == NULL) return;
    if (tail.len > 0) memcpy(room, tail.bytes, tail.len);
    ev_commit(out);
}

static void say_kept(notice_keep_job *job, const notice_kept *kept, ev_bytes tail) {
    keep_book_on_kept(job->book, &job->head, kept, tail);
    if (job->out != NULL) emit_kept(job->out, kept, tail);
}

static void say_closed(notice_keep_job *job, const notice_closed *closed) {
    keep_book_on_closed(job->book, &job->head, closed);
    if (job->out != NULL && !keep_emit_closed(job->out, closed)) job->out = NULL;
}

void notice_keep_refuse(notice_keep_job *job, const notice_raise *raise, uint8_t reason) {
    notice_refused refused = {.kind = raise->kind, .request = NOTICE_REQUEST_RAISE, .reason = reason};
    memcpy(refused.subject, raise->subject, sizeof refused.subject);
    if (job->out != NULL && !keep_emit_refused(job->out, &refused)) job->out = NULL;
}

static bool same_content(const notice_keep_job *job, uint32_t place, const entry_wish *wish) {
    const notice_row *row = &job->book->rows[place];
    notice_raise stored = row->kept.raise;
    notice_raise asked = *wish->raise;
    if (row->kept.level != wish->level) return false;
    stored.source = asked.source;
    stored.source_system = asked.source_system;
    if (memcmp(&stored, &asked, sizeof stored) != 0) return false;
    return memcmp(job->book->texts[place], wish->tail.bytes, wish->tail.len) == 0;
}

static void change(notice_keep_job *job, uint32_t place, const entry_wish *wish) {
    const notice_row *row = &job->book->rows[place];
    notice_kept kept = {.number = row->kept.number, .since_s = row->kept.since_s, .level = wish->level,
                        .step = row->how == 0 ? row->kept.step : wish->first, .raise = *wish->raise};
    if (core_narrow_u16(row->kept.change + 1u, &kept.change)) say_kept(job, &kept, wish->tail);
}

static bool place_ready(notice_keep_job *job) {
    notice_closed closed = {.how = NOTICE_HOW_OLD};
    uint32_t news;
    if (notice_keep_next_place(job->book) != NOTICE_BOOK_NONE) return true;
    news = notice_keep_oldest_news(job->book, job->now_s);
    if (news == NOTICE_BOOK_NONE) return false;
    closed.number = job->book->rows[news].kept.number;
    say_closed(job, &closed);
    return true;
}

typedef enum entry_step { ENTRY_DONE, ENTRY_FULL, ENTRY_NEW, ENTRY_KNOWN } entry_step;

static void emit_new_entry(notice_keep_job *job, const entry_wish *wish, uint32_t since_s) {
    notice_kept kept = {.number = job->book->last_number + 1, .since_s = since_s, .change = 1, .level = wish->level,
                        .step = wish->first, .raise = *wish->raise};
    say_kept(job, &kept, wish->tail);
}

static bool open_new(notice_keep_job *job, const entry_wish *wish, uint32_t since_s) {
    if (!place_ready(job)) return false;
    emit_new_entry(job, wish, since_s);
    return true;
}

static void close_old(notice_keep_job *job, uint64_t number) {
    notice_closed closed = {.number = number, .how = NOTICE_HOW_OLD};
    say_closed(job, &closed);
}

static bool follow_on(notice_keep_job *job, uint32_t place, const entry_wish *wish) {
    const notice_kept *last = &job->book->rows[place].kept;
    uint32_t since_s = last->since_s;
    close_old(job, last->number);
    return open_new(job, wish, since_s);
}

static bool has_room(const notice_keep_job *job, uint32_t place, const entry_wish *wish) {
    if (place != NOTICE_BOOK_NONE && notice_keep_holds_place(&job->book->rows[place], job->now_s)) return true;
    return notice_keep_held(job->book, job->table->full_kind, job->now_s) < wish->held_most;
}

static bool comes_back(const notice_keep_job *job, const notice_row *row) {
    return row->kept.change < UINT16_MAX && notice_keep_age(job->now_s, row->closed_s) <= NOTICE_KEEP_COMES_BACK_S;
}

static bool keep_known(notice_keep_job *job, uint32_t place, const entry_wish *wish) {
    const notice_row *row = &job->book->rows[place];
    bool number_left = job->book->last_number < UINT32_MAX;
    if (row->how == 0 && row->kept.change == UINT16_MAX) return number_left && follow_on(job, place, wish);
    if (row->how == 0 || comes_back(job, row)) {
        change(job, place, wish);
        return true;
    }
    return number_left && open_new(job, wish, job->now_s);
}

static void record_known(notice_keep_job *job, uint32_t place, const entry_wish *wish) {
    const notice_row *row = &job->book->rows[place];
    if (row->how == 0 && row->kept.change == UINT16_MAX) {
        uint32_t since_s = row->kept.since_s;
        if (job->book->last_number == UINT32_MAX) return;
        close_old(job, row->kept.number);
        if (place_ready(job)) emit_new_entry(job, wish, since_s);
    } else if (row->how == 0 || comes_back(job, row)) {
        change(job, place, wish);
    } else if (job->book->last_number < UINT32_MAX && place_ready(job)) {
        emit_new_entry(job, wish, job->now_s);
    }
}

static entry_step entry_plan(const notice_keep_job *job, const entry_wish *wish, uint32_t place) {
    bool is_open = place != NOTICE_BOOK_NONE && job->book->rows[place].how == 0;
    if (is_open && same_content(job, place, wish)) return ENTRY_DONE;
    if (!is_open && wish->again) return ENTRY_DONE;
    if (!has_room(job, place, wish)) return ENTRY_FULL;
    return place != NOTICE_BOOK_NONE ? ENTRY_KNOWN : ENTRY_NEW;
}

static bool keep_entry(notice_keep_job *job, const entry_wish *wish) {
    uint32_t place = notice_book_by_cause(job->book, wish->raise->kind, wish->raise->subject);
    entry_step step = entry_plan(job, wish, place);
    if (step == ENTRY_DONE) return true;
    if (step == ENTRY_FULL) return false;
    if (step == ENTRY_KNOWN) return keep_known(job, place, wish);
    return job->book->last_number < UINT32_MAX && open_new(job, wish, job->now_s);
}

static void record_entry(notice_keep_job *job, const entry_wish *wish) {
    uint32_t place = notice_book_by_cause(job->book, wish->raise->kind, wish->raise->subject);
    entry_step step = entry_plan(job, wish, place);
    if (step == ENTRY_KNOWN) record_known(job, place, wish);
    else if (step == ENTRY_NEW && job->book->last_number < UINT32_MAX && place_ready(job)) {
        emit_new_entry(job, wish, job->now_s);
    }
}

static void report_full(notice_keep_job *job) {
    unsigned char text[sizeof full_title + sizeof full_words];
    const noticerule_row *rule = notice_keep_rule(job->table, job->table->full_kind);
    notice_raise raise = {.kind = job->table->full_kind, .source = job->head.seq, .source_system = job->system,
                          .title_bytes = sizeof full_title - 1, .words_bytes = sizeof full_words - 1};
    entry_wish wish = {.raise = &raise, .tail = {.bytes = text, .len = (sizeof full_title - 1) + (sizeof full_words - 1)},
                       .held_most = NOTICE_BOOK_ROWS};
    if (rule == NULL || job->table->full_kind == 0) return;
    memcpy(text, full_title, sizeof full_title - 1);
    memcpy(text + sizeof full_title - 1, full_words, sizeof full_words - 1);
    wish.level = noticerule_level(rule, 0, 0) & UINT8_MAX;
    wish.first = rule->first & UINT8_MAX;
    record_entry(job, &wish);
}

static bool needs_answer(const noticerule_row *rule, const notice_raise *raise) {
    return raise->choices != 0 || (rule->action != NOTICERULE_ACTION_NONE && rule->action != NOTICERULE_ACTION_LOOK);
}

static void take_raise(notice_keep_job *job, const notice_keep_ask *ask) {
    const notice_raise *raise = ask->raise;
    bool own_kind = raise->kind == job->table->full_kind;
    const noticerule_row *rule = own_kind ? NULL : notice_keep_rule(job->table, raise->kind);
    entry_wish wish = {.raise = raise, .tail = ask->tail, .held_most = NOTICE_KEEP_PLAIN_MOST,
                       .again = ask->heard == NOTICE_KEEP_HEARD_AGAIN};
    uint8_t reason = notice_keep_fault(rule, raise, ask->tail);
    if (reason != 0) {
        notice_keep_refuse(job, raise, reason);
        return;
    }
    if (ask->heard == NOTICE_KEEP_HEARD_LATE) return;
    wish.level = noticerule_level(rule, raise->facts, raise->choices) & UINT8_MAX;
    wish.first = rule->first & UINT8_MAX;
    if (wish.level == NOTICE_NOW || needs_answer(rule, raise)) wish.held_most = NOTICE_KEEP_URGENT_MOST;
    if (keep_entry(job, &wish)) return;
    notice_keep_refuse(job, raise, NOTICE_REASON_FULL);
    report_full(job);
}

static void take_over(notice_keep_job *job, const notice_keep_ask *ask) {
    const notice_over *over = ask->over;
    uint32_t place = notice_book_by_cause(job->book, over->kind, over->subject);
    notice_closed closed = {.source = over->source, .person = over->person, .source_system = over->source_system, .how = over->how};
    if (ask->heard == NOTICE_KEEP_HEARD_LATE || over->kind == job->table->full_kind) return;
    if (place == NOTICE_BOOK_NONE || job->book->rows[place].how != 0) return;
    closed.number = job->book->rows[place].kept.number;
    say_closed(job, &closed);
}

static void end_full(notice_keep_job *job) {
    static const uint8_t no_subject[NOTICE_SUBJECT_BYTES];
    uint32_t place = notice_book_by_cause(job->book, job->table->full_kind, no_subject);
    notice_closed closed = {.how = NOTICE_HOW_OVER};
    if (place == NOTICE_BOOK_NONE || job->book->rows[place].how != 0) return;
    if (notice_keep_held(job->book, job->table->full_kind, job->now_s) > NOTICE_KEEP_ROOM_AGAIN) return;
    closed.number = job->book->rows[place].kept.number;
    say_closed(job, &closed);
}

void notice_keep_take(notice_keep_job *job, const notice_keep_ask *ask) {
    if (ask->raise != NULL) take_raise(job, ask);
    if (ask->over != NULL) take_over(job, ask);
    end_full(job);
}
