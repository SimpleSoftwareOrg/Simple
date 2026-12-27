#include "apps/club/app/tests/club_hand_matrix.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_order_kit.h"

enum {
    MATRIX_ARGS_BYTES = 256,
    MATRIX_BASE_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES | CLUB_LIFE_HAS_KEY,
    MATRIX_GENERAL_CALLS = 18,
    MATRIX_NIGHT_S = 28800,
    MATRIX_EDIT_LEAD_S = 120,
    MATRIX_PROBE_KEY_BYTES = 24
};

static char matrix_args[MATRIX_ARGS_BYTES];
static char matrix_probe_post[CLUB_LIFE_POST_CHARS];
static const char matrix_route_on[] =
    "\"action\":\"route_set\",\"route_id\":11,\"channel\":10,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\"";
static const char matrix_pictures[] =
    "\"action\":\"image_base_set\",\"base_url\":\"https://media.club.example/events/\"";

static bool matrix_set_channel(uint8_t mode, bool enabled) {
    (void)snprintf(matrix_args, sizeof matrix_args,
                   "\"action\":\"channel_set\",\"channel\":10,\"mode\":%u,\"enabled\":%s,\"lang_count\":1,\"name\":\"telegram_test\"",
                   (unsigned)mode, enabled ? "true" : "false");
    return club_life_call("posting", matrix_args);
}

static bool matrix_sync_channel(const hand_matrix_world *world) {
    return matrix_set_channel(world->mode_now, world->chan_enabled != 0u);
}

static void matrix_event_hex(uint32_t number, char out[CLUB_LIFE_POST_CHARS]) {
    uint8_t raw[16];
    club_order_id(raw, number);
    for (uint32_t index = 0; index < 16u; index++) {
        (void)snprintf(out + 2u * index, 3, "%02x", (unsigned)raw[index]);
    }
}

static club_order_words matrix_event_words;

static void matrix_seed_event(int64_t start_utc) {
    matrix_event_words = (club_order_words){
        .name = "Cobalt Night",
        .short_en = "Cobalt Night event",
        .short_bg = "Cobalt Night event",
        .dress_en = "",
        .dress_bg = "",
        .variant = "cover",
        .picture = "cobalt.jpg",
        .start_utc = start_utc,
        .end_utc = start_utc + MATRIX_NIGHT_S
    };
    club_order_world_words(HAND_MATRIX_EVENT_NUMBER, &matrix_event_words);
    club_order_world_set(HAND_MATRIX_EVENT_NUMBER, 0, "published");
}

static bool matrix_boot(hand_matrix_world *world, int64_t start_utc) {
    memset(world, 0, sizeof *world);
    world->has_flags = MATRIX_BASE_HAS;
    world->mode_now = 1;
    world->chan_enabled = 1;
    world->start_utc = start_utc;
    if (!club_life_start(world->has_flags)) return false;
    for (uint32_t step = 0; step < MATRIX_GENERAL_CALLS; step++) {
        if (!club_life_setup(step)) return false;
    }
    if (!club_life_call("posting", matrix_pictures) || !club_life_call("posting", matrix_route_on)) return false;
    matrix_seed_event(start_utc);
    return club_life_switch(true) && club_life_call("sync", "\"action\":\"run\"") && club_life_pass(HAND_MATRIX_SETTLE_S);
}

static int64_t matrix_start_for(const hand_matrix_cell *cell) {
    int64_t base_s = HOSTSIM_WALL_START + HAND_MATRIX_SETTLE_S + HAND_MATRIX_PLAN_LEAD_S;
    if (cell->back_when == HAND_BACK_AFTER_START) return base_s + 1800;
    return base_s + HAND_MATRIX_START_FAR_S;
}

static bool matrix_ids(hand_matrix_world *world) {
    matrix_event_hex(HAND_MATRIX_EVENT_NUMBER, world->event_hex);
    return club_life_event_post(HAND_MATRIX_EVENT_NUMBER, HAND_MATRIX_CHANNEL, "en", world->post_hex);
}

static bool matrix_edit_text(const char *post_hex, const char *words) {
    (void)snprintf(matrix_args, sizeof matrix_args, "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"%s\"", post_hex, words);
    return club_life_call("posting", matrix_args);
}

static bool matrix_make_planned(hand_matrix_world *world, uint32_t lead_s) {
    world->due_utc = club_life_wall() + (int64_t)lead_s;
    if (!matrix_edit_text(world->post_hex, "Cobalt Night first line")) return false;
    return club_life_approve(world->post_hex) && club_life_schedule_at(world->post_hex, world->due_utc);
}

static bool matrix_make_live(hand_matrix_world *world) {
    if (!matrix_make_planned(world, HAND_MATRIX_DUE_LEAD_S)) return false;
    if (!club_life_pass(HAND_MATRIX_SETTLE_S)) return false;
    world->base_sends = club_life_telegram.sends;
    world->base_edits = club_life_telegram.edits;
    world->base_deletes = club_life_telegram.deletes;
    world->had_online = club_life_telegram_online("Cobalt Night") > 0u ? 1u : 0u;
    return world->had_online != 0u;
}

static bool matrix_hold_mode(bool use_429) {
    if (use_429) {
        club_life_telegram.side = CLUB_LIFE_SIDE_429_WAIT;
        return true;
    }
    return club_life_switch(false);
}

static bool matrix_make_due_held(hand_matrix_world *world, bool use_429) {
    if (!matrix_hold_mode(use_429)) return false;
    if (!matrix_make_planned(world, HAND_MATRIX_DUE_LEAD_S)) return false;
    return club_life_pass(HAND_MATRIX_DUE_LEAD_S + HAND_MATRIX_TICK_S);
}

static bool matrix_make_edit_held(hand_matrix_world *world, bool use_429) {
    world->is_edit = 1;
    if (!matrix_make_live(world) || !matrix_hold_mode(use_429)) return false;
    if (!matrix_edit_text(world->post_hex, "Cobalt Night corrected line")) return false;
    return club_life_approve(world->post_hex) && club_life_pass(HAND_MATRIX_TICK_S);
}

static bool matrix_make_delete_held(hand_matrix_world *world, bool use_429) {
    world->is_delete = 1;
    if (!matrix_make_live(world) || !matrix_hold_mode(use_429)) return false;
    return club_life_withdraw(world->post_hex) && club_life_pass(HAND_MATRIX_TICK_S);
}

static bool matrix_make_planned_hand(hand_matrix_world *world) {
    world->mode_now = 2;
    if (!matrix_sync_channel(world)) return false;
    return matrix_make_planned(world, HAND_MATRIX_PLAN_LEAD_S);
}

static bool matrix_make_withdrawn(hand_matrix_world *world, bool with_old) {
    world->is_withdrawn = 1;
    if (with_old) {
        if (!matrix_make_live(world)) return false;
        if (!matrix_edit_text(world->post_hex, "Cobalt Night corrected line")) return false;
        if (!club_life_approve(world->post_hex)) return false;
    } else if (!matrix_make_planned(world, HAND_MATRIX_PLAN_LEAD_S)) {
        return false;
    }
    return club_life_withdraw(world->post_hex);
}

static bool matrix_dispatch_other(hand_matrix_wait wait_kind, hand_matrix_world *world) {
    switch (wait_kind) {
    case HAND_WAIT_DELETE_429: return matrix_make_delete_held(world, true);
    case HAND_WAIT_DELETE_OFF: return matrix_make_delete_held(world, false);
    case HAND_WAIT_PLANNED_HAND: return matrix_make_planned_hand(world);
    case HAND_WAIT_WITHDRAWN_NEW: return matrix_make_withdrawn(world, false);
    case HAND_WAIT_WITHDRAWN_OLD: return matrix_make_withdrawn(world, true);
    default: return false;
    }
}

static bool matrix_dispatch_wait(hand_matrix_wait wait_kind, hand_matrix_world *world) {
    switch (wait_kind) {
    case HAND_WAIT_PLANNED: return matrix_make_planned(world, HAND_MATRIX_PLAN_LEAD_S);
    case HAND_WAIT_DUE_429: return matrix_make_due_held(world, true);
    case HAND_WAIT_DUE_OFF: return matrix_make_due_held(world, false);
    case HAND_WAIT_EDIT_429: return matrix_make_edit_held(world, true);
    case HAND_WAIT_EDIT_OFF: return matrix_make_edit_held(world, false);
    default: return matrix_dispatch_other(wait_kind, world);
    }
}

bool hand_matrix_prepare(const hand_matrix_cell *cell, hand_matrix_world *world) {
    if (!matrix_boot(world, matrix_start_for(cell)) || !matrix_ids(world)) return false;
    return matrix_dispatch_wait(cell->wait_kind, world);
}

static bool matrix_trigger_pause(hand_matrix_world *world) {
    char key[MATRIX_PROBE_KEY_BYTES];
    club_life_side previous = club_life_telegram.side;
    bool well;
    world->is_paused = 1u;
    if (world->chan_enabled == 0u) {
        club_life_telegram.side = CLUB_LIFE_SIDE_429_WAIT;
        return true;
    }
    world->probe_num += 1u;
    (void)snprintf(key, sizeof key, "probe-%u", (unsigned)world->probe_num);
    club_life_telegram.side = CLUB_LIFE_SIDE_429_WAIT;
    well = club_life_compose(key, HAND_MATRIX_START_FAR_S, matrix_probe_post) &&
           club_life_approve(matrix_probe_post) &&
           club_life_schedule(matrix_probe_post, HAND_MATRIX_DUE_LEAD_S) &&
           club_life_pass(HAND_MATRIX_DUE_LEAD_S + HAND_MATRIX_TICK_S);
    if (!well) club_life_telegram.side = previous;
    return well;
}

static bool matrix_set_mode(hand_matrix_world *world, uint8_t mode) {
    world->mode_now = mode;
    return matrix_sync_channel(world);
}

static bool matrix_set_enabled(hand_matrix_world *world, uint8_t enabled) {
    world->chan_enabled = enabled;
    return matrix_sync_channel(world);
}

static bool matrix_set_key(hand_matrix_world *world, bool has_key) {
    if (has_key) world->has_flags |= (uint32_t)CLUB_LIFE_HAS_KEY;
    else world->has_flags &= ~(uint32_t)CLUB_LIFE_HAS_KEY;
    return club_life_restart(world->has_flags);
}

bool hand_matrix_take_way(hand_matrix_way way, hand_matrix_world *world) {
    switch (way) {
    case HAND_WAY_MANUAL: return matrix_set_mode(world, 2u);
    case HAND_WAY_DESK: return matrix_set_mode(world, 3u);
    case HAND_WAY_DISABLED: return matrix_set_enabled(world, 0u);
    case HAND_WAY_SWITCH_OFF: return club_life_switch(false);
    case HAND_WAY_PAUSE_429: return matrix_trigger_pause(world);
    case HAND_WAY_KEY_GONE: return matrix_set_key(world, false);
    default: return false;
    }
}

bool hand_matrix_give_way(hand_matrix_way way, hand_matrix_world *world) {
    switch (way) {
    case HAND_WAY_MANUAL:
    case HAND_WAY_DESK: return matrix_set_mode(world, 1u);
    case HAND_WAY_DISABLED: return matrix_set_enabled(world, 1u);
    case HAND_WAY_SWITCH_OFF: return club_life_switch(true);
    case HAND_WAY_PAUSE_429: club_life_telegram.side = CLUB_LIFE_SIDE_WELL; return true;
    case HAND_WAY_KEY_GONE: return matrix_set_key(world, true);
    default: return false;
    }
}

bool hand_matrix_do_restart(hand_matrix_world *world) {
    return club_life_restart(world->has_flags);
}

bool hand_matrix_pass(uint64_t seconds) {
    return club_life_pass(seconds);
}

static uint64_t matrix_delta_to(int64_t target_utc) {
    int64_t now_utc = club_life_wall();
    if (target_utc <= now_utc) return 0u;
    return (uint64_t)(target_utc - now_utc);
}

static bool matrix_advance_to(int64_t target_utc) {
    uint64_t gap = matrix_delta_to(target_utc);
    if (gap == 0u) return true;
    if (gap > HAND_MATRIX_TICK_S) {
        hostsim_advance(&club_sim_host, (gap - HAND_MATRIX_TICK_S) * 1000u);
        return club_life_pass(HAND_MATRIX_TICK_S);
    }
    return club_life_pass(gap);
}

bool hand_matrix_wait_until_back(const hand_matrix_cell *cell, hand_matrix_world *world) {
    switch (cell->back_when) {
    case HAND_BACK_BEFORE_TICK: return true;
    case HAND_BACK_AFTER_TICK: return club_life_pass(HAND_MATRIX_TICK_S);
    case HAND_BACK_INSIDE_LATE: return matrix_advance_to(world->due_utc + HAND_MATRIX_LATE_STEP_S);
    case HAND_BACK_AFTER_LATE: return matrix_advance_to(world->due_utc + HAND_MATRIX_OVER_LATE_S);
    case HAND_BACK_AFTER_START: return matrix_advance_to(world->start_utc + HAND_MATRIX_LATE_STEP_S);
    case HAND_BACK_NEVER: return true;
    default: return false;
    }
}
