#include <stdint.h>
#include <string.h>

#include "lib/rt/evtake/tests/evtake_app.h"

static int64_t add_around(int64_t total, int64_t amount) {
    uint64_t bits = (uint64_t)total + (uint64_t)amount;
    int64_t sum;
    memcpy(&sum, &bits, sizeof sum);
    return sum;
}

static void emit_bytes(ev_out *out, uint16_t kind, const void *bytes, uint32_t len) {
    unsigned char *place = ev_reserve(out, kind, len);
    if (place == NULL) return;
    memcpy(place, bytes, len);
    ev_commit(out);
}

static void clerk_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const evtake_desk_book *book = ev_view_state(view, 0, sizeof(evtake_desk_book));
    evtake_desk_ask ask;
    evtake_count_add add;
    evtake_desk_reply reply;
    uint16_t serial = 0;
    (void)head;
    if (book != NULL) memcpy(&serial, &book->asks, sizeof serial);
    memcpy(&ask, payload, sizeof ask);
    add = (evtake_count_add){.key = ask.key, .amount = ask.amount, .mode = ask.mode, .serial = serial};
    reply = (evtake_desk_reply){.key = ask.key, .total = (int64_t)ask.amount + ask.note_bytes};
    if (ask.mode == EVTAKE_ASK_FORWARD || ask.mode == EVTAKE_ASK_BOTH) {
        emit_bytes(out, EVTAKE_FRONT_ADD, &add, sizeof add);
    }
    if (ask.mode == EVTAKE_ASK_REPLY || ask.mode == EVTAKE_ASK_BOTH) {
        emit_bytes(out, EVTAKE_SLOT_REPLY, &reply, sizeof reply);
    }
}

static void clerk_on_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    evtake_count_added added;
    evtake_desk_reply reply;
    (void)view;
    (void)head;
    memcpy(&added, payload, sizeof added);
    reply = (evtake_desk_reply){.key = added.key, .total = added.total};
    emit_bytes(out, EVTAKE_SLOT_REPLY, &reply, sizeof reply);
}

static void clerk_on_mark(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    evtake_mark_note note;
    evtake_desk_reply reply;
    evtake_count_add add;
    (void)view;
    (void)head;
    memcpy(&note, payload, sizeof note);
    if (note.starts != EVTAKE_NOTE_KEY) return;
    reply = (evtake_desk_reply){.key = EVTAKE_NOTE_KEY, .total = note.system};
    add = (evtake_count_add){.key = EVTAKE_NOTE_KEY - 1u, .amount = 1, .mode = EVTAKE_ASK_FORWARD, .serial = 0};
    emit_bytes(out, EVTAKE_SLOT_REPLY, &reply, sizeof reply);
    emit_bytes(out, EVTAKE_FRONT_ADD, &add, sizeof add);
}

static void book_on_ask(void *state, const ev_head *head, const unsigned char *payload) {
    evtake_desk_book *book = state;
    evtake_desk_ask ask;
    memcpy(&ask, payload, sizeof ask);
    book->asks++;
    book->amount = add_around(book->amount, ask.amount);
    book->last_cause = head->cause;
}

static void book_on_reply(void *state, const ev_head *head, const unsigned char *payload) {
    evtake_desk_book *book = state;
    evtake_desk_reply reply;
    memcpy(&reply, payload, sizeof reply);
    book->replies++;
    book->totals = add_around(book->totals, reply.total);
    book->last_cause = head->cause;
}

static void book_on_added(void *state, const ev_head *head, const unsigned char *payload) {
    evtake_desk_book *book = state;
    (void)payload;
    book->added++;
    book->last_cause = head->cause;
}

static void book_on_mark(void *state, const ev_head *head, const unsigned char *payload) {
    evtake_desk_book *book = state;
    (void)payload;
    book->marks++;
    book->last_cause = head->cause;
}

static void book_on_started(void *state, const ev_head *head, const unsigned char *payload) {
    evtake_desk_book *book = state;
    ev_started started;
    memcpy(&started, payload, sizeof started);
    book->starts = started.starts;
    book->last_cause = head->cause;
}

static void book_on_batch(void *state, const ev_head *head, const unsigned char *payload) {
    evtake_desk_book *book = state;
    (void)payload;
    book->batches++;
    book->last_cause = head->cause;
}

static void book_on_line(void *state, const ev_head *head, const unsigned char *payload) {
    evtake_desk_book *book = state;
    (void)payload;
    book->lines++;
    book->last_cause = head->cause;
}

static void book_on_refused(void *state, const ev_head *head, const unsigned char *payload) {
    evtake_desk_book *book = state;
    (void)payload;
    book->refusals++;
    book->last_cause = head->cause;
}

static const ev_emit ask_emits[] = {
    {.kind = EVTAKE_FRONT_ADD, .most = 1, .entry = &evtake_count_add_entry},
    {.kind = EVTAKE_SLOT_REPLY, .most = 1, .entry = &evtake_desk_reply_entry},
};

static const ev_emit added_emits[] = {
    {.kind = EVTAKE_SLOT_REPLY, .most = 1, .entry = &evtake_desk_reply_entry},
};

static const ev_handler clerk_handlers[] = {
    {.kind = EVTAKE_DESK_ASK, .least = sizeof(evtake_desk_ask), .entry = &evtake_desk_ask_entry, .handle = clerk_on_ask,
     .emits = ask_emits, .emit_count = 2},
    {.kind = EVTAKE_FRONT_ADDED, .least = sizeof(evtake_count_added), .entry = &evtake_count_added_entry,
     .handle = clerk_on_added, .emits = added_emits, .emit_count = 1},
    {.kind = EVTAKE_DESK_MARK, .least = sizeof(evtake_mark_note), .entry = &evtake_mark_note_entry,
     .handle = clerk_on_mark, .emits = ask_emits, .emit_count = 2},
};

static const ev_fold book_folds[] = {
    {.kind = EVTAKE_DESK_ASK, .least = sizeof(evtake_desk_ask), .entry = &evtake_desk_ask_entry, .fold = book_on_ask},
    {.kind = EVTAKE_DESK_REPLY, .least = sizeof(evtake_desk_reply), .entry = &evtake_desk_reply_entry,
     .fold = book_on_reply},
    {.kind = EVTAKE_FRONT_ADDED, .least = sizeof(evtake_count_added), .entry = &evtake_count_added_entry,
     .fold = book_on_added},
    {.kind = EVTAKE_DESK_MARK, .least = sizeof(evtake_mark_note), .entry = &evtake_mark_note_entry,
     .fold = book_on_mark},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = book_on_started},
    {.kind = EVTAKE_DESK_BATCH, .least = sizeof(evtake_desk_batch), .entry = &evtake_desk_batch_entry,
     .fold = book_on_batch},
    {.kind = EVTAKE_DESK_LINE, .least = sizeof(evtake_desk_batch), .entry = &evtake_desk_line_entry,
     .fold = book_on_line},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = book_on_refused},
};

static const ev_selector book_selectors[] = {
    {.name = "desk.book", .offset = 0, .bytes = sizeof(evtake_desk_book), .folds = book_folds, .fold_count = 8},
};

static const ev_read book_reads[] = {{.selector = "desk.book", .bytes = sizeof(evtake_desk_book)}};

static const ev_entry *const clerk_slots[] = {&evtake_desk_reply_entry};

const ev_module evtake_desk_clerk_module = {.name = "desk.clerk", .handlers = clerk_handlers, .handler_count = 3,
                                            .reads = book_reads, .read_count = 1, .selectors = book_selectors,
                                            .selector_count = 1, .slots = clerk_slots, .slot_count = 1,
                                            .state_bytes = sizeof(evtake_desk_book)};

static void counter_on_add(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const evtake_count_totals *totals = ev_view_state(view, 0, sizeof(evtake_count_totals));
    evtake_count_add add;
    evtake_count_added added;
    evtake_mark_note note;
    (void)head;
    memcpy(&add, payload, sizeof add);
    added.key = add.key;
    added.total = (int64_t)add.amount + add.serial;
    if (totals != NULL) added.total = add_around(added.total, totals->sums[add.key % EVTAKE_SUM_SLOTS]);
    emit_bytes(out, EVTAKE_COUNT_ADDED, &added, sizeof added);
    if (add.key >= EVTAKE_NOTE_KEY) {
        note = (evtake_mark_note){.starts = EVTAKE_NOTE_KEY, .system = EVTAKE_TALLY + 1u, .reserved = 0, .spare = 0};
        emit_bytes(out, EVTAKE_TALLY_MARK, &note, sizeof note);
    }
}

static void counter_on_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                               ev_out *out) {
    ev_started started;
    evtake_mark_note note;
    (void)head;
    memcpy(&started, payload, sizeof started);
    note = (evtake_mark_note){.starts = started.starts, .system = ev_view_system(view), .reserved = 0, .spare = 0};
    emit_bytes(out, EVTAKE_TALLY_MARK, &note, sizeof note);
}

static void totals_on_add(void *state, const ev_head *head, const unsigned char *payload) {
    evtake_count_totals *totals = state;
    evtake_count_add add;
    int64_t *sum;
    memcpy(&add, payload, sizeof add);
    sum = &totals->sums[add.key % EVTAKE_SUM_SLOTS];
    *sum = add_around(*sum, add.amount);
    totals->last_cause = head->cause;
}

static void totals_on_added(void *state, const ev_head *head, const unsigned char *payload) {
    evtake_count_totals *totals = state;
    (void)payload;
    totals->added++;
    totals->last_cause = head->cause;
}

static void totals_on_mark(void *state, const ev_head *head, const unsigned char *payload) {
    evtake_count_totals *totals = state;
    (void)payload;
    totals->marks++;
    totals->last_cause = head->cause;
}

static void totals_on_started(void *state, const ev_head *head, const unsigned char *payload) {
    evtake_count_totals *totals = state;
    (void)payload;
    totals->starts++;
    totals->last_cause = head->cause;
}

static const ev_emit add_emits[] = {
    {.kind = EVTAKE_COUNT_ADDED, .most = 1, .entry = &evtake_count_added_entry},
    {.kind = EVTAKE_TALLY_MARK, .most = 1, .entry = &evtake_mark_note_entry},
};

static const ev_emit started_emits[] = {
    {.kind = EVTAKE_TALLY_MARK, .most = 1, .entry = &evtake_mark_note_entry},
};

static const ev_handler counter_handlers[] = {
    {.kind = EVTAKE_COUNT_ADD, .least = sizeof(evtake_count_add), .entry = &evtake_count_add_entry,
     .handle = counter_on_add, .emits = add_emits, .emit_count = 2},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = counter_on_started, .emits = started_emits, .emit_count = 1},
};

static const ev_fold totals_folds[] = {
    {.kind = EVTAKE_COUNT_ADD, .least = sizeof(evtake_count_add), .entry = &evtake_count_add_entry,
     .fold = totals_on_add},
    {.kind = EVTAKE_COUNT_ADDED, .least = sizeof(evtake_count_added), .entry = &evtake_count_added_entry,
     .fold = totals_on_added},
    {.kind = EVTAKE_TALLY_MARK, .least = sizeof(evtake_mark_note), .entry = &evtake_mark_note_entry,
     .fold = totals_on_mark},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = totals_on_started},
};

static const ev_selector totals_selectors[] = {
    {.name = "count.totals", .offset = 0, .bytes = sizeof(evtake_count_totals), .folds = totals_folds,
     .fold_count = 4},
};

static const ev_read totals_reads[] = {{.selector = "count.totals", .bytes = sizeof(evtake_count_totals)}};

const ev_module evtake_count_counter_module = {.name = "count.counter", .handlers = counter_handlers,
                                               .handler_count = 2, .reads = totals_reads, .read_count = 1,
                                               .selectors = totals_selectors, .selector_count = 1,
                                               .state_bytes = sizeof(evtake_count_totals)};
