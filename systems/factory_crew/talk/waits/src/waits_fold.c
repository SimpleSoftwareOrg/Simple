#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/talk/catalog/crew_said.h"
#include "systems/factory_crew/talk/waits/src/waits_glue.h"

static void record_done(waits_run *entry, uint64_t key) {
    uint32_t place;
    if (waits_key_done(entry, key)) return;
    place = entry->done_next % WAITS_DONE_PER_RUN;
    entry->done[place] = (waits_done){.key = key, .used = 1};
    entry->done_next++;
}

static waits_streak *find_streak(waits_run *entry, uint8_t what, uint64_t about) {
    for (uint32_t index = 0; index < WAITS_PER_RUN; index++) {
        waits_streak *streak = &entry->streaks[index];
        if (streak->used != 0 && streak->what == what && streak->about == about) return streak;
    }
    return NULL;
}

static uint32_t streak_count(const waits_run *entry) {
    uint32_t count = 0;
    while (count < WAITS_PER_RUN && entry->streaks[count].used != 0) count++;
    return count;
}

static void save_streak(waits_run *entry, const waits_slot *slot) {
    waits_streak *streak = find_streak(entry, slot->what, slot->about);
    uint32_t next_stills = slot->stills < UINT32_MAX ? slot->stills + 1u : UINT32_MAX;
    if (streak == NULL) {
        uint32_t count = streak_count(entry);
        if (count == WAITS_PER_RUN) {
            for (uint32_t move = 0; move + 1u < WAITS_PER_RUN; move++) entry->streaks[move] = entry->streaks[move + 1u];
            count = WAITS_PER_RUN - 1u;
        }
        streak = &entry->streaks[count];
        entry->streak_next = count + 1u;
    }
    *streak = (waits_streak){
        .about = slot->about, .started_us = slot->started_us, .stills = next_stills, .what = slot->what, .used = 1};
}

static void clear_streak(waits_run *entry, uint8_t what, uint64_t about) {
    for (uint32_t index = 0; index < WAITS_PER_RUN; index++) {
        waits_streak *streak = &entry->streaks[index];
        if (streak->used == 0 || streak->what != what || streak->about != about) continue;
        for (uint32_t move = index; move + 1u < WAITS_PER_RUN; move++) entry->streaks[move] = entry->streaks[move + 1u];
        memset(&entry->streaks[WAITS_PER_RUN - 1u], 0, sizeof entry->streaks[0]);
        entry->streak_next = streak_count(entry);
        return;
    }
}

static waits_slot *empty_slot(waits_run *entry) {
    for (uint32_t index = 0; index < WAITS_PER_RUN; index++) {
        if (entry->slots[index].state == WAITS_STATE_EMPTY) return &entry->slots[index];
    }
    return NULL;
}

static const waits_streak *find_streak_const(const waits_run *entry, uint8_t what, uint64_t about) {
    for (uint32_t index = 0; index < WAITS_PER_RUN; index++) {
        const waits_streak *streak = &entry->streaks[index];
        if (streak->used != 0 && streak->what == what && streak->about == about) return streak;
    }
    return NULL;
}

static int64_t start_time_of(const waits_streak *streak, int64_t now_us) {
    if (streak != NULL && streak->started_us != INT64_MIN) return streak->started_us;
    return now_us;
}

static void init_slot(waits_slot *slot, const waits_run *entry, const ev_head *head, const crew_wait_asked *event) {
    const waits_streak *streak = find_streak_const(entry, event->what, event->about);
    waitrule_answer answer;
    *slot = (waits_slot){.key = event->key, .about = event->about, .asked_seq = head->seq,
                         .asked_us = head->time_us,
                         .started_us = start_time_of(streak, head->time_us), .warm_s = event->warm_s,
                         .context_tokens = event->context_tokens, .stills = streak != NULL ? streak->stills : 0,
                         .what = event->what, .state = WAITS_STATE_OPEN, .has_time = ev_time_known(head) ? 1 : 0};
    answer = waits_ask_rule(slot, head->time_us);
    if (slot->has_time != 0 && answer.verdict == WAITRULE_HOLD) {
        slot->until_us = waits_add_seconds(head->time_us, answer.hold_s);
    }
}

static waits_run *open_run(waits_book *book, uint64_t run, int64_t now_us) {
    waits_run *entry = waits_ensure_run(book, run);
    if (entry == NULL) return NULL;
    if (entry->run != run) {
        memset(entry, 0, sizeof *entry);
        entry->run = run;
    }
    entry->last_us = now_us;
    return entry;
}

static void refuse_run(waits_book *book, const crew_wait_asked *event) {
    book->refused[book->dropped_runs % WAITS_REFUSED] = (waits_refusal){.run = event->run, .key = event->key};
    book->dropped_runs++;
}

void waits_book_on_asked(waits_book *book, const ev_head *head, const crew_wait_asked *event) {
    waits_run *entry;
    waits_slot *slot;
    if (event->run == 0 || event->what < CREW_WAIT_FOR_MESSAGE || event->what > CREW_WAIT_FOR_LIMIT) return;
    if (waits_asked_before(book, event->run, event->key)) {
        book->repeated_keys++;
        return;
    }
    entry = open_run(book, event->run, head->time_us);
    if (entry == NULL) {
        refuse_run(book, event);
        return;
    }
    slot = empty_slot(entry);
    if (slot == NULL) {
        book->dropped_waits++;
        return;
    }
    init_slot(slot, entry, head, event);
}

static void mark_seen(waits_run *entry, uint32_t place) {
    if (place < WAITS_HAPPENED) entry->seen |= UINT64_C(1) << place;
}

static void close_slot(waits_run *entry, waits_slot *slot, const crew_wait_over *event) {
    if (event->why == CREW_WAIT_STILL) {
        save_streak(entry, slot);
        memset(slot, 0, sizeof *slot);
        return;
    }
    clear_streak(entry, slot->what, slot->about);
    if (event->why == CREW_WAIT_REST) {
        slot->state = WAITS_STATE_RESTING;
        slot->until_us = 0;
        slot->has_time = 0;
        return;
    }
    memset(slot, 0, sizeof *slot);
}

void waits_book_on_over(waits_book *book, const ev_head *head, const crew_wait_over *event) {
    waits_run *entry = waits_run_mut(book, event->run);
    waits_slot *slot = waits_find_key(entry, event->key);
    if (entry == NULL) return;
    entry->last_us = head->time_us;
    record_done(entry, event->key);
    if (event->why == CREW_WAIT_HAPPENED) mark_seen(entry, waits_place_of(book, event->result));
    if (slot != NULL && slot->state == WAITS_STATE_OPEN) close_slot(entry, slot, event);
}

static uint32_t resume_place(waits_book *book) {
    uint32_t place = (book->resume_head + book->resume_count) % WAITS_RESUMES;
    if (book->resume_count < WAITS_RESUMES) {
        book->resume_count++;
        return place;
    }
    book->resume_head = (book->resume_head + 1u) % WAITS_RESUMES;
    book->dropped_resumes++;
    return place;
}

static void push_resume(waits_book *book, const waits_run *entry, const waits_slot *slot, const waits_happened *row) {
    book->resumes[resume_place(book)] = (waits_resume){
        .run = entry->run, .result = row->seq, .about = slot->about, .time_us = row->time_us, .what = slot->what};
}

static void wake_resting_run(waits_book *book, waits_run *entry, uint32_t place) {
    for (uint32_t index = 0; index < WAITS_PER_RUN; index++) {
        waits_slot *slot = &entry->slots[index];
        if (slot->state != WAITS_STATE_RESTING || !waits_matches_place(book, entry, slot, place)) continue;
        push_resume(book, entry, slot, &book->happened[place]);
        mark_seen(entry, place);
        memset(slot, 0, sizeof *slot);
    }
}

static void note_happened(waits_book *book, const waits_happened *row) {
    uint32_t place = book->happened_next % WAITS_HAPPENED;
    book->happened[place] = *row;
    book->happened_next++;
    for (uint32_t index = 0; index < WAITS_RUNS; index++) {
        waits_run *entry = &book->runs[index];
        entry->seen &= ~(UINT64_C(1) << place);
        if (entry->run != 0) wake_resting_run(book, entry, place);
    }
}

void waits_book_on_said(waits_book *book, const ev_head *head, const crew_talk_said *event) {
    waits_happened row = {.seq = head->seq,
                          .about = event->about,
                          .from_run = event->from_run,
                          .time_us = head->time_us,
                          .what = CREW_WAIT_FOR_MESSAGE};
    if (!crew_talk_said_holds(event)) return;
    note_happened(book, &row);
}

static bool is_notice_known(const waits_book *book, const crew_talk_given *event) {
    for (uint32_t place = 0; place < WAITS_HAPPENED; place++) {
        const waits_happened *row = &book->happened[place];
        if (row->is_given != 0 && row->about == event->said && row->target_run == event->run) return true;
    }
    return false;
}

static void mark_given(waits_book *book, const ev_head *head, uint64_t run, uint32_t place) {
    waits_run *entry = open_run(book, run, head->time_us);
    if (entry != NULL) mark_seen(entry, place);
}

void waits_book_on_given(waits_book *book, const ev_head *head, const crew_talk_given *event) {
    waits_happened row = {.seq = head->seq,
                          .about = event->said,
                          .target_run = event->run,
                          .time_us = head->time_us,
                          .what = CREW_WAIT_FOR_MESSAGE,
                          .is_given = 1};
    uint32_t place = waits_place_of(book, event->said);
    if (place < WAITS_HAPPENED) {
        mark_given(book, head, event->run, place);
        return;
    }
    if (!is_notice_known(book, event)) note_happened(book, &row);
}

bool waits_answer_holds(const crew_talk_answered *event) {
    bool has_text = event->text_bytes != 0;
    bool has_choice = event->choice != 0;
    if (event->by_whom != CREW_TALK_BY_PERSON && event->text_seal != CREW_TALK_PLAIN_TEXT) return false;
    if (event->by_whom == CREW_TALK_BY_DEFAULT) return event->author == 0 && !has_text && has_choice;
    return event->author != 0 && (has_text || has_choice);
}

void waits_book_on_answered(waits_book *book, const ev_head *head, const crew_talk_answered *event) {
    waits_happened row = {
        .seq = head->seq, .about = event->said, .time_us = head->time_us, .what = CREW_WAIT_FOR_ANSWER};
    if (!waits_answer_holds(event)) return;
    note_happened(book, &row);
}

static void anchor_slot(waits_slot *slot, int64_t now_us) {
    waitrule_answer answer;
    if (slot->state != WAITS_STATE_OPEN) return;
    if (slot->has_time == 0) {
        slot->asked_us = now_us;
        if (slot->started_us == INT64_MIN) slot->started_us = now_us;
        slot->has_time = 1;
        answer = waits_ask_rule(slot, now_us);
        slot->until_us = answer.verdict == WAITRULE_HOLD ? waits_add_seconds(now_us, answer.hold_s) : now_us;
        return;
    }
    if (slot->until_us <= now_us) {
        answer = waits_ask_rule(slot, now_us);
        if (answer.verdict == WAITRULE_HOLD) slot->until_us = waits_add_seconds(now_us, answer.hold_s);
    }
}

void waits_book_on_tick(waits_book *book, const ev_head *head, const clock_tick *event) {
    (void)event;
    book->wake_s = 0;
    if (!ev_time_known(head)) return;
    for (uint32_t index = 0; index < WAITS_RUNS * WAITS_PER_RUN; index++) {
        waits_run *entry = &book->runs[index / WAITS_PER_RUN];
        if (entry->run != 0) anchor_slot(&entry->slots[index % WAITS_PER_RUN], head->time_us);
    }
}

void waits_book_on_wake(waits_book *book, const ev_head *head, const clock_wake *event) {
    (void)head;
    book->wake_s = clockwake_fold(book->wake_s, event);
}

void waits_book_on_started(waits_book *book, const ev_head *head, const ev_started *event) {
    (void)head;
    book->starts = event->starts;
    book->wake_s = 0;
}
