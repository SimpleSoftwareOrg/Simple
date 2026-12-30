#include "lib/sim/landplain/landplain.h"

#include <string.h>

#include "rt/require.h"

enum { WAIT_MOST_S = 3600, REPEATS = 2, SPLIT_PARTS = 2 };

typedef enum { AGAIN = 0, GREEN, RED } verdict;

typedef struct red_runs {
    landworld_end end;
    uint32_t reds;
    uint32_t work_s;
    uint32_t time_s;
} red_runs;

static uint32_t rows_of(const landworld *world) {
    return world->plan->config.changes + world->plan->added;
}

static bool is_rule(const landworld *world, const landplain_rule *rule) {
    if (rule->batch_most == 0 || rule->batch_most > LANDPLAIN_BATCH || rule->judge > LANDPLAIN_RETURNS_ALL) return false;
    if (rule->machine_slots == 0 || rule->machine_slots > LANDPLAIN_SLOTS) return false;
    return rule->ends_s >= world->now_s && world->move_count + rows_of(world) <= LANDWORLD_MOVES;
}

static bool is_over(const landplain *now) {
    return now->stuck || now->world->now_s >= now->rule->ends_s;
}

static bool pass_time(landplain *now, uint32_t time_s) {
    uint32_t left_s = now->rule->ends_s - now->world->now_s;
    uint32_t step_s = time_s == 0 ? 1u : time_s;
    bool in_time = step_s <= left_s;
    return landworld_advance(now->world, now->world->now_s + (in_time ? step_s : left_s)) && in_time;
}

static void move_on(landplain *now, uint32_t *machine) {
    uint32_t machines = now->world->plan->config.machines;
    *machine = (*machine + 1u) % machines;
    if (machine == &now->machine && now->other == now->machine) now->other = (now->other + 1u) % machines;
}

static bool wait_for_answer(landplain *now, uint32_t *machine, landworld_end end, uint32_t time_s) {
    bool ends = end == LANDWORLD_DONE && time_s <= WAIT_MOST_S;
    if (end == LANDWORLD_MACHINE_FAILED) time_s = 0;
    else if (!ends) time_s = WAIT_MOST_S;
    if (pass_time(now, time_s) && ends) return true;
    move_on(now, machine);
    return false;
}

static landworld_order order_of(const landplain *now, const landworld_stack *stack, uint32_t machine) {
    uint32_t slots = now->rule->machine_slots * now->world->plan->config.machines;
    return (landworld_order){.stack = *stack, .machine = machine, .slots = slots};
}

static bool build(landplain *now, const landworld_stack *stack) {
    while (!is_over(now)) {
        const landworld_order order = order_of(now, stack, now->machine);
        if (landworld_build(now->world, &order, &now->answer) != LANDWORLD_OK) return false;
        landscore_built(now->score, &now->answer);
        if (!wait_for_answer(now, &now->machine, now->answer.end, now->answer.time_s)) continue;
        landworld_keep(now->world, &now->answer);
        return true;
    }
    return false;
}

static bool run_red_checks(landplain *now, const landworld_order *order, red_runs *all) {
    uint32_t still_red = 0;
    for (uint32_t place = 0; place < now->red_count && all->end == LANDWORLD_DONE; place++) {
        if (landworld_run(now->world, order, now->reds[place], &now->answer) != LANDWORLD_OK) return false;
        landscore_ran(now->score, &now->answer);
        all->end = now->answer.end;
        all->work_s += now->answer.work_s;
        if (now->answer.time_s > all->time_s) all->time_s = now->answer.time_s;
        if (now->answer.reds == 0) continue;
        now->reds[still_red] = now->reds[place];
        still_red++;
    }
    all->reds = still_red;
    return true;
}

static bool repeat_reds(landplain *now, const landworld_stack *stack) {
    uint32_t *machine = now->rule->repeats_elsewhere ? &now->other : &now->machine;
    const landworld_order order = order_of(now, stack, *machine);
    red_runs all = {.end = LANDWORLD_DONE};
    uint32_t shared_s;
    if (!run_red_checks(now, &order, &all)) return false;
    shared_s = now->world->plan->config.build_fixed_s + (all.work_s + order.slots - 1u) / order.slots;
    if (!wait_for_answer(now, machine, all.end, shared_s > all.time_s ? shared_s : all.time_s)) return false;
    now->red_count = all.reds;
    return true;
}

static bool repeat_until_sure(landplain *now, const landworld_stack *stack) {
    for (uint32_t repeats = 0; repeats < REPEATS && now->red_count > 0;) {
        if (is_over(now)) return false;
        if (repeat_reds(now, stack)) repeats++;
    }
    return true;
}

static verdict judge_reds(landplain *now, const landworld_stack *stack) {
    bool has_more = now->answer.reds > LANDWORLD_REDS;
    now->red_count = has_more ? LANDWORLD_REDS : now->answer.reds;
    memcpy(now->reds, now->answer.red, sizeof now->reds);
    if (!repeat_until_sure(now, stack)) return AGAIN;
    if (now->red_count > 0) return RED;
    if (!has_more) return GREEN;
    move_on(now, &now->machine);
    return AGAIN;
}

static verdict judge(landplain *now, const landworld_stack *stack) {
    if (!build(now, stack)) return AGAIN;
    if (now->rule->judge == LANDPLAIN_LANDS_ALL) return GREEN;
    return now->rule->judge == LANDPLAIN_RETURNS_ALL ? RED : judge_reds(now, stack);
}

static bool has_left(const landworld *world, const landworld_stack *stack) {
    for (uint32_t place = 0; place < stack->count; place++) {
        uint32_t leaves_s = world->plan->changes[stack->changes[place]].leaves_s;
        if (leaves_s != 0 && leaves_s <= world->now_s) return true;
    }
    return false;
}

static landworld_stack piece_of(const landworld_stack *batch, uint32_t cuts, uint32_t from) {
    landworld_stack piece = {.count = 0};
    for (uint32_t place = from; place == from || (cuts >> place & 1u) == 0; place++) {
        piece.changes[piece.count] = batch->changes[place];
        piece.count++;
    }
    return piece;
}

static void settle(landplain *now, const landworld_stack *piece, bool lands) {
    if (lands) {
        now->stuck = !landscore_landed(now->score, now->world, piece) ||
                     landworld_move_main(now->world, piece, now->world->move_count) != LANDWORLD_OK;
    } else {
        now->stuck = !landscore_sent_back(now->score, now->world, piece->changes[0]) || !landworld_send_back(now->world, piece->changes[0]);
    }
}

static void do_batch(landplain *now) {
    uint32_t cuts = 1u << now->batch.count;
    uint32_t from = 0;
    while (from < now->batch.count && !is_over(now)) {
        const landworld_stack piece = piece_of(&now->batch, cuts, from);
        uint32_t moves = now->world->move_count;
        verdict said;
        if (has_left(now->world, &piece)) return;
        said = judge(now, &piece);
        if (said == AGAIN) continue;
        if (moves != now->world->move_count || has_left(now->world, &piece)) return;
        if (said == RED && piece.count > 1) {
            cuts |= 1u << (from + piece.count / SPLIT_PARTS);
            continue;
        }
        settle(now, &piece, said == GREEN);
        from += piece.count;
    }
}

static void add_by_arrival(landplain *now, uint16_t change) {
    const landworld_change *rows = now->world->plan->changes;
    landworld_stack *batch = &now->batch;
    uint32_t place = batch->count;
    if (place == now->rule->batch_most) {
        place--;
        if (rows[batch->changes[place]].arrives_s <= rows[change].arrives_s) return;
    } else {
        batch->count++;
    }
    for (; place > 0 && rows[batch->changes[place - 1u]].arrives_s > rows[change].arrives_s; place--) {
        batch->changes[place] = batch->changes[place - 1u];
    }
    batch->changes[place] = change;
}

static void pick_batch(landplain *now) {
    uint32_t count = landworld_open(now->world, now->open, LANDWORLD_ROWS);
    rigor_require(count <= LANDWORLD_ROWS);
    now->batch.count = 0;
    for (uint32_t place = 0; place < count; place++) add_by_arrival(now, now->open[place]);
}

static void wait_for_change(landplain *now) {
    uint32_t next_s = now->rule->ends_s;
    for (uint32_t change = 0; change < rows_of(now->world); change++) {
        const landworld_change *row = &now->world->plan->changes[change];
        if (row->arrives_s > now->world->now_s && row->arrives_s < next_s) next_s = row->arrives_s;
    }
    now->stuck = !landworld_advance(now->world, next_s);
}

bool landplain_run(landplain *now, landworld *world, const landplain_rule *rule, landscore *score) {
    memset(now, 0, sizeof *now);
    memset(score, 0, sizeof *score);
    if (!is_rule(world, rule)) return false;
    now->world = world;
    now->rule = rule;
    now->score = score;
    now->other = 1u % world->plan->config.machines;
    while (!is_over(now)) {
        pick_batch(now);
        if (now->batch.count > 0) do_batch(now);
        else wait_for_change(now);
    }
    landscore_end(score, world);
    return !now->stuck;
}
