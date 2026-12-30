#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/work/marks/src/marks_glue.h"

int64_t marks_safe_time(const ev_head *head) {
    if (!ev_time_known(head) || head->time_us < 0) return 0;
    return head->time_us;
}

bool marks_owns_factory(const marks_book *book, uint64_t person) {
    if (book == NULL || person == 0) return false;
    for (uint32_t idx = 0; idx < MARKS_FACTORY_OWNERS; idx++) {
        if (book->factory_owners[idx] == person) return true;
    }
    return false;
}

static bool same_text(const char *left, uint16_t left_len, const char *right, uint16_t right_len) {
    return left_len == right_len && left_len > 0 && memcmp(left, right, left_len) == 0;
}

uint32_t marks_find_model_num(const marks_book *book, const char *model, uint16_t model_bytes) {
    if (book == NULL || model == NULL || model_bytes == 0 || model_bytes > CREW_MODEL_MOST) return 0;
    for (uint32_t idx = 0; idx < MARKS_MODELS_MOST; idx++) {
        const marks_model *entry = &book->models[idx];
        if (entry->model_num != 0 && same_text(entry->model, entry->model_bytes, model, model_bytes)) {
            return entry->model_num;
        }
    }
    return 0;
}

uint32_t marks_ensure_model_num(marks_book *book, const char *model, uint16_t model_bytes) {
    uint32_t found = marks_find_model_num(book, model, model_bytes);
    if (found != 0) return found;
    if (model == NULL || model_bytes == 0 || model_bytes > CREW_MODEL_MOST) return 0;
    for (uint32_t idx = 0; idx < MARKS_MODELS_MOST; idx++) {
        marks_model *entry = &book->models[idx];
        if (entry->model_num != 0) continue;
        entry->model_num = idx + 1u;
        entry->model_bytes = model_bytes;
        memcpy(entry->model, model, model_bytes);
        return entry->model_num;
    }
    book->dropped_models++;
    return 0;
}

const marks_exam *marks_find_exam(const marks_book *book, uint64_t number) {
    if (book == NULL || number == 0) return NULL;
    for (uint32_t idx = 0; idx < MARKS_EXAMS_MOST; idx++) {
        if (book->exams[idx].number == number) return &book->exams[idx];
    }
    return NULL;
}

const marks_exam *marks_find_exam_by_key(const marks_book *book, const marks_exam_key *key) {
    if (book == NULL || key == NULL || key->digest == NULL) return NULL;
    for (uint32_t idx = 0; idx < MARKS_EXAMS_MOST; idx++) {
        const marks_exam *exam = &book->exams[idx];
        if (exam->number == 0) continue;
        if (exam->job != key->job || exam->program != key->program) continue;
        if (memcmp(exam->digest, key->digest, CREW_DIGEST_BYTES) != 0) continue;
        if (same_text(exam->model, exam->model_bytes, key->model, key->model_bytes)) return exam;
    }
    return NULL;
}

bool marks_exam_matches_role(const marks_exam *exam, const marks_role_spec *spec) {
    if (exam == NULL || spec == NULL) return false;
    if (exam->job != spec->job || exam->program != spec->program) return false;
    if (exam->vendor != spec->vendor || exam->effort != spec->effort) return false;
    return same_text(exam->model, exam->model_bytes, spec->model, spec->model_bytes);
}

marks_role *marks_find_role_slot(marks_book *book, uint8_t job, uint8_t work_class, uint8_t rung) {
    marks_role *empty = NULL;
    for (uint32_t idx = 0; idx < MARKS_ROLES_MOST; idx++) {
        marks_role *role = &book->roles[idx];
        if (role->used == 0) {
            if (empty == NULL) empty = role;
            continue;
        }
        if (role->job == job && role->work_class == work_class && role->rung == rung) return role;
    }
    return empty;
}

const marks_role *marks_role_of(const marks_book *book, uint8_t job, uint8_t work_class, uint8_t rung) {
    if (book == NULL || job == 0 || work_class == 0) return NULL;
    for (uint32_t idx = 0; idx < MARKS_ROLES_MOST; idx++) {
        const marks_role *role = &book->roles[idx];
        if (role->used != 0 && role->job == job && role->work_class == work_class && role->rung == rung) {
            return role;
        }
    }
    return NULL;
}

const marks_run *marks_find_run(const marks_book *book, uint64_t run) {
    if (book == NULL || run == 0) return NULL;
    for (uint32_t idx = 0; idx < MARKS_RUNS_MOST; idx++) {
        if (book->runs[idx].run == run) return &book->runs[idx];
    }
    return NULL;
}

marks_run *marks_find_run_mut(marks_book *book, uint64_t run) {
    const marks_run *found = marks_find_run(book, run);
    return found == NULL ? NULL : &book->runs[found - book->runs];
}

scorebook_cell *marks_find_cell_mut(marks_book *book, const scorebook_key *key) {
    const scorebook_cell *found = scorebook_find(book->cells, MARKS_CELLS_MOST, key);
    return found == NULL ? NULL : &book->cells[found - book->cells];
}

scorebook_piece *marks_find_piece_mut(scorebook_cell *cell, uint64_t item) {
    if (cell == NULL || item == 0) return NULL;
    for (uint32_t idx = 0; idx < cell->count; idx++) {
        if (cell->pieces[idx].item == item) return &cell->pieces[idx];
    }
    return NULL;
}

static bool score_key_of(const marks_book *book, const marks_key *key, scorebook_key *skey) {
    uint32_t model_num = key == NULL ? 0 : marks_find_model_num(book, key->model, key->model_bytes);
    if (key == NULL || key->job == 0 || model_num == 0) return false;
    *skey = (scorebook_key){.job = key->job, .work_class = key->work_class, .model = model_num};
    return true;
}

static uint32_t closed_gone(const marks_gone *gone, int64_t now_us) {
    uint32_t closed = gone->failed;
    for (uint32_t idx = 0; idx < gone->landed; idx++) {
        scorebook_piece piece = {.ended_us = gone->landed_us[idx], .marks = SCOREBOOK_MARK_LANDED};
        closed += scorebook_end_of(&piece, now_us) != SCOREBOOK_IS_OPEN ? 1u : 0u;
    }
    return closed;
}

static uint32_t closed_count_of(const marks_book *book, const marks_role *role, int64_t now_us) {
    scorebook_key key = {.job = role->job, .work_class = role->work_class, .model = role->model_num};
    const scorebook_cell *cell = scorebook_find(book->cells, MARKS_CELLS_MOST, &key);
    scorebook_sums sums = scorebook_sum(cell, now_us);
    if (cell == NULL) return 0;
    return sums.pieces - sums.open + closed_gone(&book->gone[cell - book->cells], now_us);
}

static marks_choice make_choice(const marks_role *role, bool is_trial) {
    marks_choice choice = {0};
    if (role == NULL) return choice;
    choice.found = 1;
    choice.is_trial = is_trial ? 1 : 0;
    choice.not_examined = role->not_examined;
    choice.exam = role->exam;
    choice.job = role->job;
    choice.work_class = role->work_class;
    choice.rung = role->rung;
    choice.program = role->program;
    choice.effort = role->effort;
    choice.vendor = role->vendor;
    choice.model_bytes = role->model_bytes;
    memcpy(choice.model, role->model, role->model_bytes);
    return choice;
}

static const marks_role *pick_role(const marks_book *book, const marks_pick *pick, bool want_proven) {
    const marks_role *best = NULL;
    for (uint32_t idx = 0; idx < MARKS_ROLES_MOST; idx++) {
        const marks_role *role = &book->roles[idx];
        if (role->used == 0 || role->job != pick->job || role->work_class != pick->work_class) continue;
        bool proven = closed_count_of(book, role, pick->now_us) >= SCOREBOOK_ENOUGH;
        if (proven != want_proven) continue;
        if (best == NULL || role->rung < best->rung) best = role;
    }
    return best;
}

static const marks_role *first_role(const marks_book *book, const marks_pick *pick) {
    const marks_role *best = NULL;
    for (uint32_t idx = 0; idx < MARKS_ROLES_MOST; idx++) {
        const marks_role *role = &book->roles[idx];
        if (role->used == 0 || role->job != pick->job || role->work_class != pick->work_class) continue;
        if (best == NULL || role->rung < best->rung) best = role;
    }
    return best;
}

marks_choice marks_choose(const marks_book *book, const marks_pick *pick) {
    const marks_role *primary = book == NULL || pick == NULL || pick->job == 0 ? NULL : first_role(book, pick);
    const marks_role *proven = NULL;
    const marks_role *trial = NULL;
    if (primary == NULL) return (marks_choice){0};
    if (pick->work_class != CREW_PLAIN) return make_choice(primary, false);
    proven = pick_role(book, pick, true);
    if (proven == NULL) return make_choice(primary, false);
    trial = pick_role(book, pick, false);
    if (trial != NULL && pick->turn % MARKS_TRIAL_EVERY == MARKS_TRIAL_EVERY - 1u) {
        return make_choice(trial, true);
    }
    return make_choice(proven, false);
}

static uint32_t runs_priced_up_to(const marks_book *book, const scorebook_key *key, uint64_t most) {
    uint32_t count = 0;
    for (uint32_t idx = 0; idx < MARKS_RUNS_MOST; idx++) {
        const marks_run *run = &book->runs[idx];
        if (run->price == 0 || run->price > most || run->job != key->job) continue;
        count += run->work_class == key->work_class && run->model_num == key->model ? 1u : 0u;
    }
    return count;
}

enum { RUNS_BELOW = 9, RUNS_IN_ALL = 10 };
static const uint64_t MARKS_BISECT_DIVISOR = 2u;

static uint64_t ninth_of_ten_runs(const marks_book *book, const scorebook_key *key, uint32_t known) {
    uint32_t rank = (RUNS_BELOW * known + RUNS_IN_ALL - 1u) / RUNS_IN_ALL;
    uint64_t low = 1;
    uint64_t high = UINT64_MAX;
    while (low < high) {
        uint64_t middle = low + (high - low) / MARKS_BISECT_DIVISOR;
        if (runs_priced_up_to(book, key, middle) >= rank) {
            high = middle;
        } else {
            low = middle + 1u;
        }
    }
    return low;
}

static uint64_t highest_run_of_job(const marks_book *book, uint8_t job) {
    uint64_t highest = 0;
    for (uint32_t idx = 0; idx < MARKS_RUNS_MOST; idx++) {
        const marks_run *run = &book->runs[idx];
        if (run->job == job && run->price > highest) highest = run->price;
    }
    return highest;
}

scorebook_price marks_expect_price(const marks_book *book, const marks_key *key) {
    scorebook_key skey = {0};
    uint32_t known = 0;
    uint64_t highest = 0;
    if (book == NULL || key == NULL || key->job == 0) return (scorebook_price){0, SCOREBOOK_FROM_NOTHING};
    if (score_key_of(book, key, &skey)) known = runs_priced_up_to(book, &skey, UINT64_MAX);
    if (known >= SCOREBOOK_PRICES_ENOUGH) {
        return (scorebook_price){ninth_of_ten_runs(book, &skey, known), SCOREBOOK_FROM_CELL};
    }
    highest = highest_run_of_job(book, key->job);
    return (scorebook_price){highest, highest == 0 ? SCOREBOOK_FROM_NOTHING : SCOREBOOK_FROM_JOB};
}

scorebook_share marks_look(const marks_book *book, const marks_key *key, scorebook_measure measure, int64_t now_us) {
    scorebook_key skey;
    if (!score_key_of(book, key, &skey)) return (scorebook_share){0};
    return scorebook_look(scorebook_find(book->cells, MARKS_CELLS_MOST, &skey), measure, now_us);
}

scorebook_sums marks_sum(const marks_book *book, const marks_key *key, int64_t now_us) {
    scorebook_key skey;
    if (!score_key_of(book, key, &skey)) return (scorebook_sums){0};
    return scorebook_sum(scorebook_find(book->cells, MARKS_CELLS_MOST, &skey), now_us);
}

scorebook_difference marks_compare(const marks_book *book, const marks_pair *pair, scorebook_measure measure,
                                   int64_t now_us) {
    scorebook_key left_key;
    scorebook_key right_key;
    if (pair == NULL) return SCOREBOOK_TOO_FEW;
    if (!score_key_of(book, pair->left, &left_key) || !score_key_of(book, pair->right, &right_key)) {
        return SCOREBOOK_TOO_FEW;
    }
    return scorebook_compare(scorebook_find(book->cells, MARKS_CELLS_MOST, &left_key),
                             scorebook_find(book->cells, MARKS_CELLS_MOST, &right_key), measure, now_us);
}
