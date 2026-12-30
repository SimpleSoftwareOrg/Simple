#include "apps/club/app/tests/club_hand_matrix.h"

#include <stdio.h>
#include <string.h>

static hand_matrix_world run_world;
static hand_matrix_snap run_before;
static hand_matrix_snap run_snap;

const char *hand_matrix_wait_name(hand_matrix_wait wait_kind) {
    static const char *const names[HAND_WAITS_COUNT] = {
        "planned", "due_429", "due_off", "edit_429", "edit_off",
        "delete_429", "delete_off", "planned_hand", "withdrawn_new", "withdrawn_old"
    };
    return (size_t)wait_kind < HAND_WAITS_COUNT ? names[wait_kind] : "unknown";
}

const char *hand_matrix_way_name(hand_matrix_way way) {
    static const char *const names[HAND_WAYS_COUNT] = {
        "manual", "desk", "disabled", "switch_off", "pause_429", "key_gone"
    };
    return (size_t)way < HAND_WAYS_COUNT ? names[way] : "unknown";
}

const char *hand_matrix_back_name(hand_matrix_back back_when) {
    static const char *const names[HAND_BACKS_COUNT] = {
        "before_tick", "after_tick", "inside_late", "after_late", "after_start", "never"
    };
    return (size_t)back_when < HAND_BACKS_COUNT ? names[back_when] : "unknown";
}

void hand_matrix_cell_name(const hand_matrix_cell *cell, char out[HAND_MATRIX_NAME_BYTES]) {
    const char *mode = cell->pair_mode == 1u ? "nest" : (cell->pair_mode == 2u ? "seq" : "one");
    (void)snprintf(out, HAND_MATRIX_NAME_BYTES, "%s/%s+%s/%s/%s/r%u/o%u",
                   hand_matrix_wait_name(cell->wait_kind), hand_matrix_way_name(cell->first_way),
                   cell->pair_mode != 0u ? hand_matrix_way_name(cell->second_way) : "-",
                   hand_matrix_back_name(cell->back_when), mode,
                   (unsigned)cell->restart_when, (unsigned)cell->second_first);
}

static void run_dump(const hand_matrix_cell *cell, const char *moment, uint32_t faults) {
    char name[HAND_MATRIX_NAME_BYTES];
    hand_matrix_cell_name(cell, name);
    (void)fprintf(stderr, "CELL %s @%s faults=0x%x page=[%s|%s|%s] row=[%s|%s|%s] sends=%u edits=%u dels=%u on=%u alerts=%u\n",
                  name, moment, (unsigned)faults, run_snap.page_state, run_snap.page_leaves, run_snap.page_held,
                  run_snap.row_list, run_snap.row_state, run_snap.row_warning,
                  (unsigned)run_snap.sends, (unsigned)run_snap.edits, (unsigned)run_snap.deletes,
                  (unsigned)run_snap.online_count, (unsigned)run_snap.alert_count);
    for (uint32_t index = 0u; index < run_snap.alert_count; index++) {
        (void)fprintf(stderr, "  ALERT[%u]: %s\n", (unsigned)index, run_snap.alert_lines[index]);
    }
    if (cell->verbose != 0u || faults != 0u) {
        (void)fprintf(stderr, "  SHOW: %s\n  WHERE: %s\n", run_snap.show_text, run_snap.where_text);
        if (run_snap.approve_checked != 0u) {
            (void)fprintf(stderr, "  APPROVE: %s\n", run_snap.approve_text);
        }
    }
}

static bool run_take_both(const hand_matrix_cell *cell) {
    if (cell->wait_kind != HAND_WAIT_PLANNED_HAND) {
        if (!hand_matrix_take_way(cell->first_way, &run_world)) return false;
    }
    if (cell->pair_mode == 1u) {
        if (!hand_matrix_take_way(cell->second_way, &run_world)) return false;
    }
    if (cell->restart_when == HAND_RESTART_WHILE_AWAY) {
        return hand_matrix_do_restart(&run_world);
    }
    return true;
}

static bool run_give_nested(const hand_matrix_cell *cell) {
    if (cell->second_first != 0u) {
        bool second_done = hand_matrix_give_way(cell->second_way, &run_world);
        if (!hand_matrix_give_way(cell->first_way, &run_world)) return false;
        return second_done || hand_matrix_give_way(cell->second_way, &run_world);
    }
    return hand_matrix_give_way(cell->first_way, &run_world) && hand_matrix_give_way(cell->second_way, &run_world);
}

static bool run_give_both(const hand_matrix_cell *cell) {
    if (cell->back_when == HAND_BACK_NEVER) return true;
    if (cell->pair_mode == 2u) {
        if (!hand_matrix_give_way(cell->first_way, &run_world)) return false;
        if (!hand_matrix_take_way(cell->second_way, &run_world)) return false;
        if (!hand_matrix_give_way(cell->second_way, &run_world)) return false;
    } else if (cell->pair_mode == 1u) {
        if (!run_give_nested(cell)) return false;
    } else if (!hand_matrix_give_way(cell->first_way, &run_world)) {
        return false;
    }
    run_world.back_done = 1u;
    if (cell->restart_when == HAND_RESTART_AFTER_BACK) return hand_matrix_do_restart(&run_world);
    return true;
}

static uint32_t run_observe(const hand_matrix_cell *cell, const char *moment, bool keep_before) {
    uint32_t faults;
    if (!hand_matrix_read_snap(&run_world, &run_snap)) return HAND_FAULT_SETUP_FAILED;
    if (strcmp(moment, "hour") == 0) hand_matrix_probe_approve(&run_world, &run_snap);
    if (keep_before) run_before = run_snap;
    faults = hand_matrix_judge_moment(&run_world, &run_before, &run_snap, moment);
    if (cell->verbose != 0u || faults != 0u) run_dump(cell, moment, faults);
    return faults;
}

static bool run_match_known(const hand_matrix_cell *cell, const hand_matrix_known *entry) {
    return cell->wait_kind == entry->wait_kind && cell->first_way == entry->first_way &&
           cell->second_way == entry->second_way && cell->back_when == entry->back_when &&
           cell->restart_when == entry->restart_when && cell->pair_mode == entry->pair_mode &&
           cell->second_first == entry->second_first;
}

static uint32_t run_expected_faults(const hand_matrix_cell *cell, const hand_matrix_known *known,
                                    uint32_t count, bool *found) {
    *found = false;
    for (uint32_t index = 0u; index < count; index++) {
        if (!run_match_known(cell, &known[index])) continue;
        *found = true;
        return known[index].faults;
    }
    return 0u;
}

static void run_clear_initial_429(const hand_matrix_cell *cell) {
    bool is_429_wait = cell->wait_kind == HAND_WAIT_DUE_429 || cell->wait_kind == HAND_WAIT_EDIT_429 ||
                       cell->wait_kind == HAND_WAIT_DELETE_429;
    if (is_429_wait && cell->first_way != HAND_WAY_PAUSE_429 && cell->second_way != HAND_WAY_PAUSE_429) {
        club_life_telegram.side = CLUB_LIFE_SIDE_WELL;
    }
}

static uint32_t run_setup_fail(const hand_matrix_cell *cell, const char *step) {
    char name[HAND_MATRIX_NAME_BYTES];
    hand_matrix_cell_name(cell, name);
    (void)fprintf(stderr, "SETUP_FAIL %s at %s reply=%s\n", name, step, club_life_reply());
    return HAND_FAULT_SETUP_FAILED;
}

static const char *run_play_away(const hand_matrix_cell *cell, uint32_t *faults) {
    if (!hand_matrix_prepare(cell, &run_world)) return "prepare";
    if (!run_take_both(cell)) return "take";
    hand_matrix_left_mark_held();
    if (!hand_matrix_wait_until_back(cell, &run_world)) return "wait";
    *faults |= hand_matrix_left_judge_held(cell);
    hand_matrix_left_mark_back(cell, &run_world);
    return run_give_both(cell) ? NULL : "give";
}

static const char *run_play_back(const hand_matrix_cell *cell, uint32_t *faults) {
    run_clear_initial_429(cell);
    *faults |= run_observe(cell, "after", true);
    if (!hand_matrix_pass(HAND_MATRIX_TICK_S)) return "pass_tick";
    *faults |= run_observe(cell, "tick", false);
    if (!hand_matrix_pass(HAND_MATRIX_HOUR_S)) return "pass_hour";
    *faults |= run_observe(cell, "hour", false) | hand_matrix_left_judge(&run_world);
    if (cell->back_when == HAND_BACK_NEVER) *faults |= hand_matrix_left_judge_held(cell);
    return NULL;
}

static uint32_t run_play_moments(const hand_matrix_cell *cell) {
    static const uint32_t left = (uint32_t)HAND_FAULT_LEFT_WHILE_HELD | (uint32_t)HAND_FAULT_LEFT_AFTER_HAND |
                                 (uint32_t)HAND_FAULT_LEFT_AFTER_WITHDRAW | (uint32_t)HAND_FAULT_SENT_TWICE;
    uint32_t faults = 0u;
    const char *failed = run_play_away(cell, &faults);
    if (failed == NULL) failed = run_play_back(cell, &faults);
    if (failed != NULL) return faults | run_setup_fail(cell, failed);
    if ((faults & left) != 0u) run_dump(cell, "left", faults);
    return faults;
}

static bool run_should_follow(const hand_matrix_cell *cell) {
    return cell->wait_kind == HAND_WAIT_DUE_429 || cell->wait_kind == HAND_WAIT_DUE_OFF ||
           cell->wait_kind == HAND_WAIT_EDIT_429 || cell->wait_kind == HAND_WAIT_EDIT_OFF;
}

uint32_t hand_matrix_run_cell(const hand_matrix_cell *cell, hand_matrix_tally *tally,
                              const hand_matrix_known *known, uint32_t known_count) {
    bool has_known = false;
    uint32_t expected = run_expected_faults(cell, known, known_count, &has_known);
    uint32_t faults = run_play_moments(cell);
    if (run_should_follow(cell) && cell->back_when != HAND_BACK_NEVER) {
        uint32_t before_follow = faults;
        (void)hand_matrix_follow_alert(&run_world, &run_snap, &faults);
        if (faults != before_follow) run_dump(cell, "follow", faults);
    }
    tally->played += 1u;
    if (faults == 0u) tally->clean += 1u;
    else tally->faulted += 1u;
    if (has_known && faults == expected) tally->known_matched += 1u;
    if (faults != expected) tally->unexpected += 1u;
    return faults ^ expected;
}

void hand_matrix_print_summary(const char *label, const hand_matrix_tally *tally) {
    (void)fprintf(stderr, "SUMMARY %s: played=%u clean=%u faulted=%u known_matched=%u unexpected=%u\n",
                  label, (unsigned)tally->played, (unsigned)tally->clean, (unsigned)tally->faulted,
                  (unsigned)tally->known_matched, (unsigned)tally->unexpected);
}
