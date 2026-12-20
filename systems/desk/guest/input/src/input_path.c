#include <string.h>

#include "systems/desk/guest/input/src/input_glue.h"

static uint32_t input_lo32(uint64_t value) {
    uint32_t low = 0;
    memcpy(&low, &value, sizeof low);
    return low;
}

uint64_t input_mix(uint64_t value) {
    uint64_t mixed = value + UINT64_C(0x9E3779B97F4A7C15);
    mixed = (mixed ^ (mixed >> 30)) * UINT64_C(0xBF58476D1CE4E5B9);
    mixed = (mixed ^ (mixed >> 27)) * UINT64_C(0x94D049BB133111EB);
    return mixed ^ (mixed >> 31);
}

uint64_t input_advance_rng(uint64_t rng_state) {
    return input_mix(rng_state);
}

uint32_t input_delay_in(uint64_t rng_state, uint32_t low_us, uint32_t high_us) {
    uint64_t span = (uint64_t)(high_us - low_us) + 1u;
    uint64_t drawn = input_mix(rng_state) % span;
    return low_us + input_lo32(drawn);
}

uint64_t input_effective_rng(const input_state *state) {
    if (state->rng_state != 0 || state->rng_seed != 0) return state->rng_state;
    return UINT64_C(0x4445534B53454544);
}

uint64_t input_effective_next_req(const input_state *state) {
    return state->next_request_id == 0 ? 1u : state->next_request_id;
}

static uint32_t input_abs_diff(uint32_t first, uint32_t second) {
    return first > second ? first - second : second - first;
}

static uint32_t input_clamp_u32(uint32_t value, uint32_t limit) {
    if (limit == 0) return 0;
    return value >= limit ? limit - 1u : value;
}

static uint32_t input_clamp_signed(int64_t value, uint32_t limit) {
    uint64_t raw;
    if (limit == 0 || value <= 0) return 0;
    raw = (uint64_t)value;
    if (raw >= (uint64_t)limit) return limit - 1u;
    return input_lo32(raw);
}

static uint32_t input_bezier_axis(const uint32_t coords[3], uint32_t step_num, uint32_t total) {
    uint64_t inv = (uint64_t)(total - step_num);
    uint64_t num = (uint64_t)step_num;
    uint64_t denom = (uint64_t)total * (uint64_t)total;
    uint64_t sum = inv * inv * (uint64_t)coords[0];
    sum += UINT64_C(2) * inv * num * (uint64_t)coords[1];
    sum += num * num * (uint64_t)coords[2];
    return input_lo32((sum + denom / 2u) / denom);
}

static int64_t input_signed_offset(uint64_t rng_value, uint32_t cap) {
    uint64_t span = (uint64_t)cap * 2u + 1u;
    int64_t raw = (int64_t)(rng_value % span) - (int64_t)cap;
    if (raw == 0) return (int64_t)(cap > 0 ? 1 : 0);
    return raw;
}

static uint32_t input_path_count(uint32_t dist) {
    uint32_t points = dist == 0 ? 1u : (dist / 80u) + 2u;
    return points > INPUT_PATH_MAX_POINTS ? INPUT_PATH_MAX_POINTS : points;
}

static uint32_t input_offset_cap(uint32_t dist) {
    uint32_t cap = dist / 6u;
    if (cap < 4u) return 4u;
    return cap > 48u ? 48u : cap;
}

void input_plan_move(const input_state *state, uint32_t pos_x, uint32_t pos_y, input_click_plan *plan) {
    uint32_t diff_x = input_abs_diff(state->last_x, pos_x);
    uint32_t diff_y = input_abs_diff(state->last_y, pos_y);
    uint32_t dist = diff_x > diff_y ? diff_x : diff_y;
    uint32_t offset_cap = input_offset_cap(dist);
    uint64_t rng_val = input_mix(input_effective_rng(state));
    int64_t mid_x = ((int64_t)state->last_x + (int64_t)pos_x) / 2;
    int64_t mid_y = ((int64_t)state->last_y + (int64_t)pos_y) / 2;
    plan->start_x = input_clamp_u32(state->last_x, state->frame_width);
    plan->start_y = input_clamp_u32(state->last_y, state->frame_height);
    plan->target_x = pos_x;
    plan->target_y = pos_y;
    plan->ctrl_x = input_clamp_signed(mid_x + input_signed_offset(rng_val, offset_cap), state->frame_width);
    plan->ctrl_y = input_clamp_signed(mid_y + input_signed_offset(input_mix(rng_val), offset_cap), state->frame_height);
    plan->path_points = input_path_count(dist);
    plan->step_index = 0;
    plan->button = 0;
}

void input_plan_click(const input_state *state, const guest_input_click_wanted *event, input_click_plan *plan) {
    input_plan_move(state, event->pos_x, event->pos_y, plan);
    plan->button = event->button;
}

void input_point_at(const input_state *state, const input_click_plan *plan, uint32_t step_num, uint32_t *out_pair) {
    uint32_t axis_x[3] = {plan->start_x, plan->ctrl_x, plan->target_x};
    uint32_t axis_y[3] = {plan->start_y, plan->ctrl_y, plan->target_y};
    if (step_num >= plan->path_points) {
        out_pair[0] = plan->target_x;
        out_pair[1] = plan->target_y;
        return;
    }
    out_pair[0] = input_clamp_u32(input_bezier_axis(axis_x, step_num, plan->path_points), state->frame_width);
    out_pair[1] = input_clamp_u32(input_bezier_axis(axis_y, step_num, plan->path_points), state->frame_height);
}
