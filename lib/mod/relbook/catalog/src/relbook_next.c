#include <string.h>

#include "lib/mod/relbook/catalog/src/relbook_inner.h"

enum { SECOND_MICROS = 1000000, NOTHING_WAITS = UINT8_MAX };

const relbook_step *relbook_standing(const relbook_row *row) {
    return row->step == 0u ? NULL : &row->steps[row->step - 1u];
}

const relbook_step *relbook_coming(const relbook_row *row) {
    return row->step < row->step_count ? &row->steps[row->step] : NULL;
}

bool relbook_unless_good(const relbook_row *row) {
    const relbook_step *next = relbook_coming(row);
    return next != NULL && next->waits == RELPLAN_WAITS_UNLESS_GOOD;
}

bool relbook_has_turn(const relbook_book *book, uint32_t place) {
    for (uint32_t before = 0; before < place; before++) {
        if (book->rows[before].system == book->rows[place].system) return false;
    }
    return true;
}

static relbook_next only(relbook_what what) {
    return (relbook_next){.what = what};
}

static relbook_next tell(const relbook_row *row, uint8_t why) {
    if (row->told_step == row->step + 1u) return only(RELBOOK_REST);
    return (relbook_next){.what = RELBOOK_TELL, .why = why};
}

static relbook_next end(uint8_t result, uint8_t reason) {
    return (relbook_next){.what = RELBOOK_END, .result = result, .reason = reason};
}

static relbook_next ask(const relbook_row *row, relbook_what what) {
    uint8_t asked = what == RELBOOK_ASK_READY ? RELBOOK_ASKED_READY : RELBOOK_ASKED_WORDS;
    return only(row->asked == asked ? RELBOOK_REST : what);
}

static relbook_next time_of(const relbook_row *row, int64_t now_us) {
    const relbook_step *step = relbook_standing(row);
    relbook_next wait = {.what = RELBOOK_WAIT, .left_s = 0};
    if (step == NULL || step->wait_s == 0u) return only(RELBOOK_MOVE);
    if (row->begun_us == INT64_MIN || now_us == INT64_MIN) return wait;
    wait.left_s = step->wait_s;
    if (now_us < row->begun_us) return wait;
    if (row->begun_us < 0 && now_us > INT64_MAX + row->begun_us) return only(RELBOOK_MOVE);
    if ((now_us - row->begun_us) / SECOND_MICROS >= step->wait_s) return only(RELBOOK_MOVE);
    wait.left_s = (step->wait_s - (now_us - row->begun_us) / SECOND_MICROS) & UINT32_MAX;
    return wait;
}

static bool needs_figures(const relbook_row *row) {
    const relbook_step *step = relbook_standing(row);
    if (step == NULL || row->held != 0u) return false;
    return (step->words & (RELBOOK_GOOD | RELBOOK_NAMED)) != 0u || row->step_compared < step->answers;
}

static bool first_real_users(const relbook_row *row) {
    return row->stage == RELEASE_ONE_PERSON || row->stage == RELEASE_ON_A_COPY;
}

static uint8_t why_of(const relbook_row *row) {
    const relbook_step *step = relbook_standing(row);
    const relbook_step *next = relbook_coming(row);
    if (next->kind == RELPLAN_PERSON && row->replay != RELEASE_GREEN) return RELEASE_REPLAY_PROVES_NOTHING;
    if (row->judged.judged == RELEASE_JUDGED_WORSE) return RELEASE_GOT_WORSE;
    if (row->rebased != 0u) return RELEASE_BASE_CHANGED;
    if (first_real_users(row)) return RELEASE_ALWAYS_WAITS;
    if (row->judged.judged == RELEASE_JUDGED_TOO_FEW) return RELEASE_TOO_FEW;
    if (next->waits != RELPLAN_WAITS_YES) return NOTHING_WAITS;
    return (step->words & RELBOOK_YES) != 0u ? RELEASE_PLAN_SAYS_YES : RELEASE_ALWAYS_WAITS;
}

static relbook_next without_a_yes(const relbook_row *row, int64_t now_us) {
    relbook_next time = time_of(row, now_us);
    uint8_t why;
    if (time.what != RELBOOK_MOVE) return time;
    if (needs_figures(row)) return ask(row, RELBOOK_ASK_WORDS);
    why = why_of(row);
    return why == NOTHING_WAITS ? time : tell(row, why);
}

static relbook_next copy_of(const relbook_row *row, int64_t now_us) {
    if (now_us == INT64_MIN && row->copy_until_us != 0) return only(RELBOOK_WAIT);
    return only(row->copy_until_us > now_us && now_us != INT64_MIN ? RELBOOK_MOVE : RELBOOK_REST);
}

static relbook_next begin(const relbook_row *row, int64_t now_us, bool ready) {
    const relbook_step *next = relbook_coming(row);
    if (next->kind == RELPLAN_PERSON && row->customer == 0u) return tell(row, RELEASE_PERSON_UNKNOWN);
    if (next->kind == RELPLAN_COPY) {
        relbook_next copy = copy_of(row, now_us);
        if (copy.what != RELBOOK_MOVE) return copy;
    }
    return row->way == RELEASE_AS_SWITCH || ready ? only(RELBOOK_MOVE) : ask(row, RELBOOK_ASK_READY);
}

static relbook_next after_the_last(const relbook_row *row, int64_t now_us) {
    relbook_next time = time_of(row, now_us);
    if (row->stage == RELEASE_ONE_PERSON || row->stage == RELEASE_ON_A_COPY || row->stage == RELEASE_A_SHARE) {
        return only(RELBOOK_REST);
    }
    if (time.what != RELBOOK_MOVE) return time;
    if (row->step_compared < relbook_standing(row)->answers) return ask(row, RELBOOK_ASK_WORDS);
    if (row->stage == RELEASE_SHADOW) return end(RELEASE_TAKEN_BACK, RELEASE_PLAN_IS_OVER);
    return end(RELEASE_LIVE, RELEASE_NO_REASON);
}

static relbook_next below_of(const relbook_book *book, const relbook_row *row) {
    bool stopped = row->step > 0u && book->systems[row->system].now.result != 0u;
    return stopped ? end(RELEASE_TAKEN_BACK, RELEASE_BELOW_WAS_STOPPED) : only(RELBOOK_REST);
}

static relbook_next stop_of(const relbook_book *book, const relbook_row *row) {
    if (row->stop.why == RELEASE_SEND_BACK) return end(RELEASE_SENT_BACK, RELEASE_A_WORD);
    if (row->stop.why == RELEASE_STOP) return end(RELEASE_TAKEN_BACK, RELEASE_A_WORD);
    return row->stopped.reason != 0u ? end(RELEASE_TAKEN_BACK, RELEASE_THE_GUARD) : below_of(book, row);
}

static relbook_next go_on(const relbook_row *row, int64_t now_us, bool ready) {
    if (row->agreed_step != row->step + 1u) {
        relbook_next without = without_a_yes(row, now_us);
        if (without.what != RELBOOK_MOVE) return without;
    }
    return begin(row, now_us, ready);
}

relbook_next relbook_next_of(const relbook_book *book, uint32_t place, int64_t now_us, bool ready) {
    const relbook_row *row = &book->rows[place];
    relbook_next stop = stop_of(book, row);
    if (stop.what == RELBOOK_END) return stop;
    if (row->step == 0u && relbook_barred(book, row->new_digest, row->approval_what, row->approval)) return end(RELEASE_REFUSED, RELEASE_WAS_STOPPED);
    if (row->step_count == 0u || !relbook_has_turn(book, place)) return only(RELBOOK_REST);
    if (row->step == 0u && !relbook_from_served(book, row)) return end(RELEASE_REFUSED, RELEASE_FROM_ANOTHER_VERSION);
    if (relbook_coming(row) == NULL) return after_the_last(row, now_us);
    return relbook_held(book, row->project) ? only(RELBOOK_REST) : go_on(row, now_us, ready);
}

release_figures_wanted relbook_question(const relbook_row *row, bool words) {
    release_figures_wanted event = {.release = row->release, .step = row->step, .project = row->project, .round = row->round};
    const relbook_step *step = relbook_standing(row);
    if (!words || step == NULL) return event;
    if (row->step_compared < step->answers) event.answers = (step->answers - row->step_compared) & UINT32_MAX;
    if (relbook_coming(row) == NULL) return event;
    event.judge = (step->words & RELBOOK_GOOD) != 0u;
    event.named = (step->words & RELBOOK_NAMED) != 0u;
    if (!relbook_unless_good(row)) return event;
    event.answers = 0;
    event.named = 0;
    return event;
}
