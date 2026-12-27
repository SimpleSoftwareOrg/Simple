#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/order/src/order_part.h"

static const uint32_t NO_ANSWERS = (uint32_t)1 << LANDING_REASON_LATEST_NOT_HERE | (uint32_t)1 << LANDING_REASON_TRIALS_SILENT;
static const uint32_t OWN_DOORS = (uint32_t)1 << LANDING_REASON_NO_SETTINGS | (uint32_t)1 << LANDING_REASON_LATEST_NOT_HERE
                                | (uint32_t)1 << LANDING_REASON_TRIALS_SILENT;

static bool goes_before(const order_change *one, const order_change *other) {
    if (one->class != other->class) return one->class > other->class;
    return one->seat < other->seat;
}

const order_change *order_front(const order_book *book, uint32_t project) {
    const order_change *front = NULL;
    for (uint32_t index = 0; index < ORDER_CHANGES; index++) {
        const order_change *row = &book->changes[index];
        if (row->project != project || row->seat == 0 || row->held != 0) continue;
        if (front == NULL || goes_before(row, front)) front = row;
    }
    return front;
}

bool order_has_build_out(const order_try *now) {
    return now->out != 0 && (now->stage == ORDER_LISTS || now->stage == ORDER_BUILDS || now->stage == ORDER_HOSTED);
}

bool order_is_guarded(const order_change *row) {
    return row->guard != LANDING_GUARD_NOBODY;
}

bool order_is_moving(const order_try *now) {
    return now->out != 0 && now->stage == ORDER_MOVES;
}

bool order_is_shut(const order_line *line, uint8_t reason) {
    return (line->doors >> reason & 1u) != 0;
}

static bool waits_for_its_commit(const order_try *now) {
    return now->stage == ORDER_COMMITS && now->failures >= ORDER_FAILURES_MOST && now->others_answer == 0;
}

static bool gives_up(const order_try *now) {
    return now->failures >= ORDER_FAILURES_MOST && !waits_for_its_commit(now);
}

bool order_is_spent(const order_try *now) {
    return now->out == 0 && (now->unproven != 0 || gives_up(now) || now->moves >= ORDER_MOVES_MOST);
}

bool order_holds(const order_book *book, const order_line *line) {
    const order_change *row = order_change_of(book, line->now.change);
    if (line->now.stage == ORDER_RESTS || row == NULL || line->now.began < line->since) return false;
    return row->version == line->now.version && row->held == 0 && row->seat != 0 && !order_is_guarded(row);
}

bool order_is_fresh(const order_change *row, const order_line *line) {
    return row->tried > line->since;
}

bool order_reason_is_of_the_change(uint8_t reason) {
    return reason == BUILDASK_NOT_COVERED || reason == BUILDASK_CHECK_MISSING || reason == BUILDASK_NOT_CLAIMED
        || reason == BUILDASK_NOTHING_REQUIRED || reason == BUILDASK_NOTHING_TOUCHED;
}

uint32_t order_wait_s(uint32_t failures) {
    uint32_t wait = ORDER_WAIT_LEAST_S;
    for (uint32_t count = 1; count < failures && wait < ORDER_WAIT_MOST_S; count++) wait += wait;
    return wait < ORDER_WAIT_MOST_S ? wait : ORDER_WAIT_MOST_S;
}

static bool has_proof_settings(const order_project *row) {
    if (!order_digest_set(row->image) || !order_digest_set(row->program) || !order_digest_set(row->look)) return false;
    if (!order_digest_set(row->rules) || !order_digest_set(row->judge) || row->checks == 0 || row->checks > BUILDASK_CHECKS || row->limit_ms == 0) return false;
    return row->hosted_checks != 0 || row->without_hosted == 1;
}

static bool is_name(const char *text, size_t room) {
    return text[0] != 0 && memchr(text, 0, room) != NULL;
}

static bool is_home(const hands_project *row) {
    return is_name(row->repository, sizeof row->repository) && is_name(row->build_name, sizeof row->build_name) && row->memory_limit_bytes != 0;
}

const order_project *order_settings(const order_projects *projects, uint32_t project) {
    for (uint32_t index = 0; index < ORDER_PROJECTS && projects != NULL && project != 0; index++) {
        const order_project *row = &projects->rows[index];
        if (row->project == project) return has_proof_settings(row) ? row : NULL;
    }
    return NULL;
}

const hands_project *order_home(const hands_projects *homes, uint32_t project) {
    for (uint32_t index = 0; index < HANDS_PROJECTS && homes != NULL && project != 0; index++) {
        if (homes->rows[index].project == project) return is_home(&homes->rows[index]) ? &homes->rows[index] : NULL;
    }
    return NULL;
}

static order_act next_change(const order_seen *seen, const order_line *line) {
    const order_change *front = order_front(seen->book, line->project);
    if (line->doors != 0 || front == NULL || !order_is_fresh(front, line)) return ORDER_DOES_NOTHING;
    return order_is_guarded(front) ? ORDER_SENDS_AWAY : ORDER_ASKS_LISTS;
}

static order_act open_or_wait(const order_seen *seen, const order_line *line) {
    return intake_may_land(seen->intake, line->now.change) ? ORDER_OPENS : ORDER_DOES_NOTHING;
}

static order_act ask_hosted(const order_seen *seen, const order_line *line) {
    return order_settings(seen->projects, line->project)->without_hosted == 1 ? open_or_wait(seen, line) : ORDER_ASKS_HOSTED;
}

static bool waits_at_the_door(const order_line *line) {
    return line->now.stage == ORDER_COMMITS ? (line->doors & ~NO_ANSWERS) != 0 : line->doors != 0;
}

static order_act go_on(const order_seen *seen, const order_line *line) {
    if (waits_at_the_door(line)) return ORDER_DOES_NOTHING;
    if (order_is_spent(&line->now)) {
        return line->now.unproven == 0 && line->lost + 1 >= ORDER_LOST_MOST ? ORDER_SHUTS : ORDER_GIVES_BACK;
    }
    switch (line->now.stage) {
        case ORDER_BUILDS: return line->now.text_bytes == 0 ? ORDER_ASKS_LISTS : ORDER_ASKS_BUILD;
        case ORDER_COMMITS: return ORDER_WANTS_COMMIT;
        case ORDER_HOSTED: return ask_hosted(seen, line);
        case ORDER_MOVES: return open_or_wait(seen, line);
        default: return ORDER_ASKS_LISTS;
    }
}

static order_act end_wait(const order_line *line) {
    return line->now.stage == ORDER_COMMITS ? ORDER_WANTS_COMMIT : ORDER_TELLS_SILENCE;
}

static bool has_settings(const order_seen *seen, uint32_t project) {
    return order_settings(seen->projects, project) != NULL && order_home(seen->homes, project) != NULL;
}

static bool has_a_change(const order_book *book, uint32_t project) {
    for (uint32_t index = 0; index < ORDER_CHANGES; index++) {
        if (book->changes[index].project == project) return true;
    }
    return false;
}

static uint32_t left_of_gap(const order_seen *seen, const order_line *line) {
    if (!order_is_shut(line, LANDING_REASON_NO_SETTINGS)) return 0;
    return clockwake_left(line->gap_s, ORDER_WAIT_MOST_S, seen->time_us);
}

static bool is_silent(const order_seen *seen, const order_line *line) {
    return (order_holds(seen->book, line) && waits_for_its_commit(&line->now)) || intake_is_silent(seen->intake, line->project);
}

static uint32_t doors_wanted(const order_seen *seen, const order_line *line) {
    if (!has_a_change(seen->book, line->project)) return 0;
    if (!has_settings(seen, line->project) || left_of_gap(seen, line) != 0) return (uint32_t)1 << LANDING_REASON_NO_SETTINGS;
    if (line->misses_latest != 0) return (uint32_t)1 << LANDING_REASON_LATEST_NOT_HERE;
    return is_silent(seen, line) ? (uint32_t)1 << LANDING_REASON_TRIALS_SILENT : 0;
}

uint8_t order_door_to_turn(const order_seen *seen, const order_line *line) {
    uint32_t wanted = doors_wanted(seen, line);
    uint32_t shuts = wanted & ~line->doors;
    uint32_t turns = shuts != 0 ? shuts : line->doors & OWN_DOORS & ~wanted;
    uint8_t reason = LANDING_REASON_NO_SETTINGS;
    while (turns != 0 && (turns >> reason & 1u) == 0) reason++;
    return turns == 0 ? LANDING_REASON_NONE : reason;
}

static order_act act_in_time(const order_seen *seen, const order_line *line) {
    if (order_door_to_turn(seen, line) != LANDING_REASON_NONE) return ORDER_TURNS_THE_DOOR;
    if (line->landing == 0 || order_is_moving(&line->now) || !has_settings(seen, line->project)) return ORDER_DOES_NOTHING;
    if (!order_holds(seen->book, line)) return order_has_build_out(&line->now) ? ORDER_DROPS : next_change(seen, line);
    return line->now.out != 0 ? end_wait(line) : go_on(seen, line);
}

static uint32_t left_of_wait(const order_seen *seen, const order_line *line) {
    if (!order_holds(seen->book, line) || order_is_spent(&line->now) || order_door_to_turn(seen, line) != LANDING_REASON_NONE) return 0;
    return clockwake_left(line->now.until_s, line->now.wait_s, seen->time_us);
}

static bool time_is_known(const order_seen *seen) {
    return seen->time_us != INT64_MIN;
}

order_act order_next(const order_seen *seen, const order_line *line) {
    if (!time_is_known(seen) || left_of_wait(seen, line) != 0) return ORDER_DOES_NOTHING;
    return act_in_time(seen, line);
}

static bool waits_for_a_yes(const order_seen *seen, const order_line *line) {
    return line->now.stage >= ORDER_HOSTED && line->now.out == 0 && line->doors == 0 && order_holds(seen->book, line);
}

static bool waits_for_trials(const order_seen *seen, const order_line *line) {
    return has_settings(seen, line->project) && intake_unanswered(seen->intake, line->project) != 0;
}

static clockwake_need look_again(const order_seen *seen, const order_line *line) {
    if (has_settings(seen, line->project) && left_of_gap(seen, line) != 0) return clockwake_data(left_of_gap(seen, line), time_is_known(seen));
    if (!waits_for_a_yes(seen, line) && !waits_for_trials(seen, line)) return (clockwake_need){0};
    return clockwake_data(ORDER_LOOK_S, time_is_known(seen));
}

static clockwake_need need_of(const order_seen *seen, const order_line *line) {
    if (act_in_time(seen, line) == ORDER_DOES_NOTHING) return look_again(seen, line);
    return clockwake_data(time_is_known(seen) ? left_of_wait(seen, line) : 0, time_is_known(seen));
}

clockwake_need order_need(const order_seen *seen) {
    clockwake_need need = {0};
    for (uint32_t index = 0; index < ORDER_PROJECTS; index++) {
        if (seen->book->lines[index].project != 0) need = clockwake_least(need, need_of(seen, &seen->book->lines[index]));
    }
    return need;
}

static clockwake_need need_of_view(const ev_view *view, int64_t time_us) {
    order_seen seen = order_look(view, time_us);
    return order_need(&seen);
}

const clockwake_probe order_clock_probe = {.selector = "landing.order", .wake_offset = offsetof(order_book, wake_s), .need = need_of_view};
