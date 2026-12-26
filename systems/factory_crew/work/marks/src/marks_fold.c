#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/work/marks/src/marks_glue.h"

static void add_u128_u64(uint64_t *high, uint64_t *low, uint64_t add) {
    if (*low > UINT64_MAX - add && *high < UINT64_MAX) (*high)++;
    *low += add;
}

static void sub_u128_u64(uint64_t *high, uint64_t *low, uint64_t sub) {
    if (*low >= sub) {
        *low -= sub;
        return;
    }
    if (*high > 0) {
        (*high)--;
        *low -= sub;
        return;
    }
    *low = 0;
}

static void replace_u128(uint64_t *high, uint64_t *low, uint64_t old_val, uint64_t new_val) {
    if (new_val >= old_val) {
        add_u128_u64(high, low, new_val - old_val);
        return;
    }
    sub_u128_u64(high, low, old_val - new_val);
}

static uint64_t replace_u64_exact(uint64_t total, uint64_t old_val, uint64_t new_val) {
    if (new_val >= old_val) {
        uint64_t add = new_val - old_val;
        return total > UINT64_MAX - add ? UINT64_MAX : total + add;
    }
    uint64_t drop = old_val - new_val;
    return total > drop ? total - drop : 0;
}

static bool cell_slot_of(const marks_book *book, const scorebook_key *key, uint32_t *cell_out) {
    for (uint32_t idx = 0; idx < MARKS_CELLS_MOST; idx++) {
        const scorebook_key *cur = &book->cells[idx].key;
        if (cur->job == key->job && cur->work_class == key->work_class && cur->model == key->model) {
            *cell_out = idx;
            return true;
        }
    }
    return false;
}

static bool piece_slot_of(const scorebook_cell *cell, uint64_t item, uint32_t *slot_out) {
    if (cell == NULL || item == 0) return false;
    for (uint32_t idx = 0; idx < cell->count; idx++) {
        if (cell->pieces[idx].item == item) {
            *slot_out = idx;
            return true;
        }
    }
    return false;
}

static void detach_item_runs(marks_book *book, const scorebook_key *key, uint64_t item) {
    for (uint32_t idx = 0; idx < MARKS_RUNS_MOST; idx++) {
        marks_run *run = &book->runs[idx];
        if (run->run == 0 || run->item != item) continue;
        if (run->job != key->job || run->work_class != key->work_class || run->model_num != key->model) continue;
        run->detached = 1;
    }
}

static scorebook_key run_score_key(const marks_run *run) {
    return (scorebook_key){.job = run->job, .work_class = run->work_class, .model = run->model_num};
}

static scorebook_rc note_on_run(marks_book *book, const scorebook_fact *fact) {
    scorebook_rc status = scorebook_note(book->cells, MARKS_CELLS_MOST, fact);
    if (status == SCOREBOOK_NO_ROOM) book->dropped_cells++;
    if (status == SCOREBOOK_BAD_FACT || status == SCOREBOOK_NOT_LANDED) book->bad_judgements++;
    return status;
}

static void note_about_run(marks_book *book, const marks_run *run, scorebook_fact fact) {
    if (run->detached != 0) {
        book->gone_pieces++;
        return;
    }
    fact.key = run_score_key(run);
    fact.item = run->item;
    note_on_run(book, &fact);
}

static bool ask_exam_envelope_ok(const marks_book *book, const crew_asked *event, ev_bytes tail) {
    if (event->what != CREW_ASK_EXAM || event->caller != CREW_CALLER_PERSON) return false;
    if (!marks_owns_factory(book, event->person)) return false;
    if (event->about != 0 || event->second != 0 || event->value != 0 || event->until_us != 0) return false;
    return event->text_seal == CREW_PLAIN_TEXT && event->text_bytes == tail.len;
}

void marks_book_on_asked(marks_book *book, const ev_head *head, const crew_asked *event, ev_bytes tail) {
    marks_exam_parsed parsed;
    marks_exam_err err = {0};
    if (!ask_exam_envelope_ok(book, event, tail)) return;
    if (!marks_parse_exam(tail.bytes, tail.len, &parsed, &err)) {
        err.asked = head->seq;
        book->last_exam_err = err;
        book->bad_exams++;
    }
}

static bool seat_given_ok(const marks_book *book, const ev_head *head, const crew_seat_given *event, ev_bytes tail) {
    if (head->seq == 0 || event->item == 0 || event->job == 0) return false;
    if (event->model_bytes == 0 || event->model_bytes != tail.len || event->model_bytes > CREW_MODEL_MOST) return false;
    return marks_find_run(book, head->seq) == NULL;
}

static void keep_landing(marks_gone *gone, int64_t landed_us) {
    uint32_t latest = 0;
    if (gone->landed < SCOREBOOK_ENOUGH) {
        gone->landed_us[gone->landed] = landed_us;
        gone->landed++;
        return;
    }
    for (uint32_t idx = 1; idx < SCOREBOOK_ENOUGH; idx++) {
        if (gone->landed_us[idx] > gone->landed_us[latest]) latest = idx;
    }
    if (landed_us < gone->landed_us[latest]) gone->landed_us[latest] = landed_us;
}

static void count_gone_piece(marks_gone *gone, const scorebook_piece *piece) {
    if (scorebook_end_of(piece, piece->ended_us) == SCOREBOOK_IS_NOT_ACCEPTED) {
        gone->failed++;
    } else if ((piece->marks & SCOREBOOK_MARK_LANDED) != 0) {
        keep_landing(gone, piece->ended_us);
    }
}

static bool prepare_piece_for_run(marks_book *book, const scorebook_key *key, uint64_t item) {
    uint32_t cell_idx;
    uint32_t piece_idx;
    scorebook_cell *cell;
    if (!cell_slot_of(book, key, &cell_idx)) return true;
    cell = &book->cells[cell_idx];
    if (piece_slot_of(cell, item, &piece_idx)) return false;
    if (cell->count == SCOREBOOK_PIECES) {
        count_gone_piece(&book->gone[cell_idx], &cell->pieces[cell->next]);
        detach_item_runs(book, key, cell->pieces[cell->next].item);
    }
    return true;
}

static void reset_piece_total(marks_book *book, const scorebook_key *key, uint64_t item) {
    uint32_t cell_idx;
    uint32_t piece_idx;
    if (!cell_slot_of(book, key, &cell_idx)) return;
    if (!piece_slot_of(&book->cells[cell_idx], item, &piece_idx)) return;
    book->totals[cell_idx][piece_idx] = (marks_piece_total){0};
}

static bool leaves_before(const marks_run *left, const marks_run *right) {
    bool left_free = left->run == 0 || left->detached != 0;
    bool right_free = right->run == 0 || right->detached != 0;
    return left_free == right_free ? left->run < right->run : left_free;
}

static marks_run *push_run(marks_book *book, const ev_head *head, const crew_seat_given *event, uint32_t model_num) {
    marks_run *slot = &book->runs[0];
    for (uint32_t idx = 1; idx < MARKS_RUNS_MOST; idx++) {
        if (leaves_before(&book->runs[idx], slot)) slot = &book->runs[idx];
    }
    *slot = (marks_run){.run = head->seq, .item = event->item, .model_num = model_num,
                        .job = event->job, .work_class = event->work_class};
    return slot;
}

void marks_book_on_seat_given(marks_book *book, const ev_head *head, const crew_seat_given *event, ev_bytes tail) {
    uint32_t model_num;
    marks_run *slot;
    scorebook_key key;
    bool fresh_piece;
    scorebook_fact fact;
    if (!seat_given_ok(book, head, event, tail)) return;
    model_num = marks_ensure_model_num(book, (const char *)tail.bytes, event->model_bytes);
    if (model_num == 0) return;
    key = (scorebook_key){.job = event->job, .work_class = event->work_class, .model = model_num};
    fresh_piece = prepare_piece_for_run(book, &key, event->item);
    slot = push_run(book, head, event, model_num);
    fact = (scorebook_fact){.key = key, .what = SCOREBOOK_TRIED, .item = slot->item, .at_us = marks_safe_time(head)};
    if (note_on_run(book, &fact) != SCOREBOOK_NOTED) {
        slot->detached = 1;
        return;
    }
    if (fresh_piece) reset_piece_total(book, &key, event->item);
}

void marks_book_on_seat_ended(marks_book *book, const ev_head *head, const crew_seat_ended *event) {
    const marks_run *run = marks_find_run(book, event->run);
    if (run == NULL) {
        book->unknown_runs++;
        return;
    }
    if (event->item_end != CREW_ITEM_UP) return;
    note_about_run(book, run, (scorebook_fact){.what = SCOREBOOK_GIVEN_UP, .at_us = marks_safe_time(head)});
}

static void update_piece_total(marks_book *book, const marks_run *run, uint64_t new_price, uint32_t new_share) {
    scorebook_key key = run_score_key(run);
    uint32_t cell_idx;
    uint32_t piece_idx;
    marks_piece_total *total;
    scorebook_piece *piece;
    if (run->detached != 0) return;
    if (!cell_slot_of(book, &key, &cell_idx)) return;
    if (!piece_slot_of(&book->cells[cell_idx], run->item, &piece_idx)) return;
    total = &book->totals[cell_idx][piece_idx];
    piece = &book->cells[cell_idx].pieces[piece_idx];
    replace_u128(&total->price_high, &total->price_low, run->price, new_price);
    total->share_ppm = replace_u64_exact(total->share_ppm, run->share_ppm, new_share);
    piece->price = total->price_high != 0 ? UINT64_MAX : total->price_low;
    piece->share_ppm = total->share_ppm > UINT32_MAX ? UINT32_MAX : (total->share_ppm & UINT32_MAX);
}

static void apply_cost_to_run(marks_book *book, marks_run *run, const crew_seat_cost *event) {
    uint64_t new_price = (event->known & CREW_COST_KNOWN_PRICE) != 0 ? event->list_price : 0;
    uint32_t new_share = (event->known & CREW_COST_KNOWN_SHARE) != 0 ? event->share_ppm : 0;
    update_piece_total(book, run, new_price, new_share);
    run->price = new_price;
    run->share_ppm = new_share;
    run->has_cost = 1;
    run->has_price = (event->known & CREW_COST_KNOWN_PRICE) != 0 ? 1 : 0;
    run->has_share = (event->known & CREW_COST_KNOWN_SHARE) != 0 ? 1 : 0;
}

void marks_book_on_seat_cost(marks_book *book, const ev_head *head, const crew_seat_cost *event) {
    marks_run *run = marks_find_run_mut(book, event->run);
    (void)head;
    if (run == NULL) {
        book->unknown_runs++;
        return;
    }
    if (event->item != run->item || event->known > CREW_COST_KNOWN_ALL) {
        book->bad_costs++;
        return;
    }
    apply_cost_to_run(book, run, event);
}

static bool judged_bounds_ok(const crew_work_judged *event) {
    if (event->run == 0 || event->item == 0) return false;
    if (event->judge < CREW_JUDGE_CHECKS || event->judge > CREW_JUDGE_PERSON) return false;
    if (event->result < CREW_PASSED || event->result > CREW_MISSED) return false;
    if (event->findings > SCOREBOOK_FINDINGS_MOST) return false;
    return event->right <= event->findings;
}

static const marks_run *find_reader_run(marks_book *book, const crew_work_judged *event) {
    const marks_run *reader = event->judging_run == 0 ? NULL : marks_find_run(book, event->judging_run);
    if (event->judging_run == 0) return NULL;
    if (reader == NULL) {
        book->unknown_runs++;
        return NULL;
    }
    if (reader->item != event->item) {
        book->bad_judgements++;
        return NULL;
    }
    return reader;
}

static scorebook_fact missed_fact(const scorebook_piece *piece, int64_t at_us, uint32_t add_missed) {
    uint32_t findings = piece == NULL ? 0 : piece->findings;
    uint32_t right = piece == NULL ? 0 : piece->right;
    uint32_t total = piece == NULL ? 0 : piece->missed;
    total = total > SCOREBOOK_FINDINGS_MOST - add_missed ? SCOREBOOK_FINDINGS_MOST : total + add_missed;
    return (scorebook_fact){.what = SCOREBOOK_READ, .at_us = at_us, .findings = findings, .right = right,
                            .missed = total};
}

static void record_missed(marks_book *book, const ev_head *head, const crew_work_judged *event) {
    const marks_run *reader;
    scorebook_key key;
    scorebook_piece *piece;
    uint32_t add_missed = event->findings > 0 ? event->findings : 1u;
    if (event->judge == CREW_JUDGE_CHECKS || event->judging_run == 0) {
        book->bad_judgements++;
        return;
    }
    reader = find_reader_run(book, event);
    if (reader == NULL) return;
    key = run_score_key(reader);
    piece = marks_find_piece_mut(marks_find_cell_mut(book, &key), reader->item);
    note_about_run(book, reader, missed_fact(piece, marks_safe_time(head), add_missed));
}

static void note_reader_findings(marks_book *book, const ev_head *head, const marks_run *reader,
                                 const crew_work_judged *event) {
    scorebook_key key = run_score_key(reader);
    scorebook_piece *piece = marks_find_piece_mut(marks_find_cell_mut(book, &key), reader->item);
    note_about_run(book, reader, (scorebook_fact){.what = SCOREBOOK_READ, .at_us = marks_safe_time(head),
                                                  .findings = event->findings, .right = event->right,
                                                  .missed = piece == NULL ? 0 : piece->missed});
}

static void record_reader(marks_book *book, const ev_head *head, const marks_run *author,
                          const crew_work_judged *event) {
    const marks_run *reader;
    if (event->result == CREW_LANDED || event->result == CREW_UNDONE) {
        book->bad_judgements++;
        return;
    }
    reader = find_reader_run(book, event);
    if (event->judging_run != 0 && reader == NULL) return;
    if (event->result == CREW_SENT_BACK) {
        note_about_run(book, author, (scorebook_fact){.what = SCOREBOOK_SENT_BACK, .at_us = marks_safe_time(head)});
    }
    if (reader == NULL) return;
    if (event->result == CREW_PASSED && event->findings == 0) return;
    note_reader_findings(book, head, reader, event);
}

static void record_checks(marks_book *book, const ev_head *head, const marks_run *author,
                          const crew_work_judged *event) {
    scorebook_happened what = 0;
    if (event->result == CREW_PASSED) what = SCOREBOOK_CHECK_GREEN;
    if (event->result == CREW_SENT_BACK) what = SCOREBOOK_CHECK_RED;
    if (what == 0) {
        book->bad_judgements++;
        return;
    }
    note_about_run(book, author, (scorebook_fact){.what = what, .at_us = marks_safe_time(head)});
}

static void record_outcome(marks_book *book, const ev_head *head, const marks_run *author,
                           const crew_work_judged *event) {
    scorebook_happened what = 0;
    if (event->result == CREW_PASSED) return;
    if (event->result == CREW_SENT_BACK) what = SCOREBOOK_SENT_BACK;
    if (event->result == CREW_LANDED) what = SCOREBOOK_LANDED;
    if (event->result == CREW_UNDONE) what = SCOREBOOK_TAKEN_BACK;
    if (what == 0) {
        book->bad_judgements++;
        return;
    }
    note_about_run(book, author, (scorebook_fact){.what = what, .at_us = marks_safe_time(head)});
}

static void dispatch_judged(marks_book *book, const ev_head *head, const marks_run *author,
                            const crew_work_judged *event) {
    if (event->judge == CREW_JUDGE_CHECKS) {
        record_checks(book, head, author, event);
    } else if (event->judge == CREW_JUDGE_READER) {
        record_reader(book, head, author, event);
    } else {
        record_outcome(book, head, author, event);
    }
}

void marks_book_on_work_judged(marks_book *book, const ev_head *head, const crew_work_judged *event) {
    const marks_run *author;
    if (!judged_bounds_ok(event)) { book->bad_judgements++; return; }
    author = marks_find_run(book, event->run);
    if (author == NULL) { book->unknown_runs++; return; }
    if (author->item != event->item) { book->bad_judgements++; return; }
    if (event->result == CREW_MISSED) { record_missed(book, head, event); return; }
    dispatch_judged(book, head, author, event);
}

static marks_exam *empty_exam_slot(marks_book *book) {
    for (uint32_t idx = 0; idx < MARKS_EXAMS_MOST; idx++) {
        if (book->exams[idx].number == 0) return &book->exams[idx];
    }
    book->dropped_exams++;
    return NULL;
}

static void write_exam_slot(marks_exam *slot, const ev_head *head, const crew_exam_done *event, ev_bytes tail) {
    memset(slot, 0, sizeof *slot);
    slot->number = head->cause != 0 ? head->cause : head->seq;
    memcpy(slot->digest, event->exam_digest, CREW_DIGEST_BYTES);
    slot->tokens = event->tokens;
    slot->list_price = event->list_price;
    slot->seconds = event->seconds;
    slot->right = event->right;
    slot->asked = event->asked;
    slot->job = event->job;
    slot->program = event->program;
    slot->effort = event->effort;
    slot->vendor = event->vendor;
    slot->model_bytes = event->model_bytes;
    memcpy(slot->model, tail.bytes, event->model_bytes);
}

void marks_book_on_exam_done(marks_book *book, const ev_head *head, const crew_exam_done *event, ev_bytes tail) {
    marks_exam_key key;
    marks_exam *slot;
    bool bad_scores = event->asked == 0 || event->right > event->asked;
    bool bad_tail = event->model_bytes != tail.len || !marks_model_name_ok(tail.bytes, tail.len);
    if (bad_scores || bad_tail) {
        book->bad_exams++;
        return;
    }
    key = (marks_exam_key){.digest = event->exam_digest, .model = (const char *)tail.bytes,
                           .model_bytes = event->model_bytes, .job = event->job, .program = event->program};
    if (marks_find_exam_by_key(book, &key) != NULL) return;
    slot = empty_exam_slot(book);
    if (slot != NULL) write_exam_slot(slot, head, event, tail);
}

static void write_role_slot(marks_role *slot, const crew_role_set *event, uint32_t model_num, ev_bytes tail) {
    memset(slot, 0, sizeof *slot);
    slot->person = event->person;
    slot->exam = event->exam;
    slot->model_num = model_num;
    slot->model_bytes = event->model_bytes;
    slot->job = event->job;
    slot->work_class = event->work_class;
    slot->rung = event->rung;
    slot->program = event->program;
    slot->effort = event->effort;
    slot->vendor = event->vendor;
    slot->not_examined = event->exam == 0 ? 1 : 0;
    slot->used = 1;
    memcpy(slot->model, tail.bytes, event->model_bytes);
}

void marks_book_on_role_set(marks_book *book, const ev_head *head, const crew_role_set *event, ev_bytes tail) {
    marks_role_spec spec = {.model = (const char *)tail.bytes, .model_bytes = event->model_bytes, .job = event->job,
                            .work_class = event->work_class, .rung = event->rung, .program = event->program,
                            .effort = event->effort, .vendor = event->vendor};
    marks_role *slot;
    uint32_t model_num;
    (void)head;
    if (event->model_bytes != tail.len || !marks_model_name_ok(tail.bytes, tail.len)) {
        book->bad_roles++;
        return;
    }
    if (event->exam != 0 && !marks_exam_matches_role(marks_find_exam(book, event->exam), &spec)) {
        book->bad_roles++;
        return;
    }
    slot = marks_find_role_slot(book, event->job, event->work_class, event->rung);
    if (slot == NULL) { book->dropped_roles++; return; }
    model_num = marks_ensure_model_num(book, spec.model, spec.model_bytes);
    if (model_num != 0) write_role_slot(slot, event, model_num, tail);
}
