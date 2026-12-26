#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/catalog/tests/crew_work_kit.h"

typedef struct crew_row {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} crew_row;

typedef struct crew_layout {
    const char *name;
    const crew_row *rows;
    size_t row_count;
    uint32_t fixed_bytes;
    uint32_t tail_bytes;
} crew_layout;

static const crew_row crew_asked_rows[] = {
    {"answer_to", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"person", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"about", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"second", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"value", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"until_us", EV_I64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"text_bytes", EV_U16, EV_TAIL_PART, 48, 1, true, 0, 512},
    {"what", EV_U8, EV_PLAIN, 50, 1, true, 1, 20},
    {"caller", EV_U8, EV_PLAIN, 51, 1, true, 1, 2},
    {"text_seal", EV_U8, EV_PLAIN, 52, 1, true, 0, 255},
    {"reserved", EV_U8, EV_RESERVED, 53, 3, false, 0, 0},
};

static const crew_row crew_answered_rows[] = {
    {"asked", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"made", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"result", EV_U8, EV_PLAIN, 16, 1, true, 1, 9},
    {"reserved", EV_U8, EV_RESERVED, 17, 7, false, 0, 0},
};

static const crew_row account_added_rows[] = {
    {"account", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"person", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"login", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"login_version", EV_U32, EV_PLAIN, 24, 1, false, 0, 0},
    {"goal_milli", EV_U16, EV_PLAIN, 28, 1, true, 0, 1000},
    {"reserve_milli", EV_U16, EV_PLAIN, 30, 1, true, 0, 1000},
    {"runs_at_once", EV_U16, EV_PLAIN, 32, 1, true, 1, 64},
    {"name_bytes", EV_U16, EV_TAIL_PART, 34, 1, true, 1, 104},
    {"vendor", EV_U8, EV_PLAIN, 36, 1, true, 1, 32},
    {"basis", EV_U8, EV_PLAIN, 37, 1, true, 1, 2},
    {"own_work", EV_U8, EV_PLAIN, 38, 1, true, 0, 1},
    {"name_seal", EV_U8, EV_PLAIN, 39, 1, true, 0, 255},
};

static const crew_row account_changed_rows[] = {
    {"account", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"person", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"until_us", EV_I64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"value", EV_U32, EV_PLAIN, 24, 1, false, 0, 0},
    {"what", EV_U8, EV_PLAIN, 28, 1, true, 1, 5},
    {"reserved", EV_U8, EV_RESERVED, 29, 3, false, 0, 0},
};

static const crew_row account_lent_rows[] = {
    {"account", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"owner", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"person", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"goal", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"until_us", EV_I64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"state", EV_U8, EV_PLAIN, 40, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 41, 7, false, 0, 0},
};

static const crew_row account_bound_rows[] = {
    {"goal", EV_U64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"account", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"person", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"vendor", EV_U8, EV_PLAIN, 24, 1, true, 1, 32},
    {"reserved", EV_U8, EV_RESERVED, 25, 7, false, 0, 0},
};

static const crew_row vendor_rule_rows[] = {
    {"read_us", EV_I64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"person", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"page_digest", EV_U8, EV_PLAIN, 16, 32, false, 0, 0},
    {"vendor", EV_U8, EV_PLAIN, 48, 1, true, 1, 32},
    {"own_program_only", EV_U8, EV_PLAIN, 49, 1, true, 0, 2},
    {"login_on_server", EV_U8, EV_PLAIN, 50, 1, true, 0, 2},
    {"account_change", EV_U8, EV_PLAIN, 51, 1, true, 0, 3},
    {"public_code", EV_U8, EV_PLAIN, 52, 1, true, 0, 2},
    {"reserved", EV_U8, EV_RESERVED, 53, 3, false, 0, 0},
};

static const crew_row limit_seen_rows[] = {
    {"account", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"read_us", EV_I64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"resets_us", EV_I64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"early_end_us", EV_I64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"late_end_us", EV_I64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"used_ppm", EV_U32, EV_PLAIN, 40, 1, false, 0, 0},
    {"pace_ppm_per_hour", EV_U32, EV_PLAIN, 44, 1, false, 0, 0},
    {"window", EV_U8, EV_PLAIN, 48, 1, true, 1, 32},
    {"state", EV_U8, EV_PLAIN, 49, 1, true, 1, 7},
    {"known", EV_U8, EV_PLAIN, 50, 1, true, 0, 31},
    {"source", EV_U8, EV_PLAIN, 51, 1, true, 1, 2},
    {"limit_group", EV_U8, EV_PLAIN, 52, 1, true, 0, 32},
    {"reserved", EV_U8, EV_RESERVED, 53, 3, false, 0, 0},
};

static const crew_row pace_changed_rows[] = {
    {"account", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"owner", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"since_us", EV_I64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"resets_us", EV_I64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"forecast_ppm", EV_U32, EV_PLAIN, 32, 1, false, 0, 0},
    {"goal_ppm", EV_U32, EV_PLAIN, 36, 1, false, 0, 0},
    {"window", EV_U8, EV_PLAIN, 40, 1, true, 1, 32},
    {"state", EV_U8, EV_PLAIN, 41, 1, true, 0, 3},
    {"limit_group", EV_U8, EV_PLAIN, 42, 1, true, 0, 32},
    {"reserved", EV_U8, EV_RESERVED, 43, 5, false, 0, 0},
};

static const crew_row reset_held_rows[] = {
    {"account", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"person", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"valid_until_us", EV_I64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"count", EV_U8, EV_PLAIN, 24, 1, true, 0, 32},
    {"reserved", EV_U8, EV_RESERVED, 25, 7, false, 0, 0},
};

static const crew_row purse_set_rows[] = {
    {"purse", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"above", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"person", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"login", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"limit", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"act", EV_U64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"period", EV_U8, EV_PLAIN, 48, 1, true, 1, 2},
    {"kind", EV_U8, EV_PLAIN, 49, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 50, 6, false, 0, 0},
};

static const crew_row purse_used_rows[] = {
    {"purse", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"answer", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"amount", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"basis", EV_U8, EV_PLAIN, 32, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 33, 7, false, 0, 0},
};

static const crew_row purse_shut_rows[] = {
    {"purse", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"used", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"limit", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"reason", EV_U8, EV_PLAIN, 24, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 25, 7, false, 0, 0},
};

static const crew_row role_set_rows[] = {
    {"person", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"exam", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"job", EV_U8, EV_PLAIN, 16, 1, true, 1, 32},
    {"work_class", EV_U8, EV_PLAIN, 17, 1, true, 1, 2},
    {"rung", EV_U8, EV_PLAIN, 18, 1, true, 0, 7},
    {"program", EV_U8, EV_PLAIN, 19, 1, true, 1, 32},
    {"effort", EV_U8, EV_PLAIN, 20, 1, true, 0, 5},
    {"vendor", EV_U8, EV_PLAIN, 21, 1, true, 1, 32},
    {"model_bytes", EV_U16, EV_TAIL_PART, 22, 1, true, 1, 64},
};

static const crew_row seat_asked_rows[] = {
    {"step.seq", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"step.cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"step.epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"item", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"goal", EV_U64, EV_PLAIN, 24, 1, true, 1, INT64_MAX},
    {"person", EV_U64, EV_PLAIN, 32, 1, true, 1, INT64_MAX},
    {"run_before", EV_U64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"tokens_left", EV_U64, EV_PLAIN, 48, 1, false, 0, 0},
    {"minutes_left", EV_U32, EV_PLAIN, 56, 1, false, 0, 0},
    {"job", EV_U8, EV_PLAIN, 60, 1, true, 1, 32},
    {"work_class", EV_U8, EV_PLAIN, 61, 1, true, 1, 2},
    {"is_public", EV_U8, EV_PLAIN, 62, 1, true, 0, 1},
    {"faults", EV_U8, EV_PLAIN, 63, 1, true, 0, 32},
    {"level", EV_U8, EV_PLAIN, 64, 1, true, 1, 4},
    {"worst_origin", EV_U8, EV_PLAIN, 65, 1, true, 1, 4},
    {"own_work", EV_U8, EV_PLAIN, 66, 1, true, 0, 1},
    {"place", EV_U8, EV_PLAIN, 67, 1, true, 0, 16},
    {"marks", EV_U8, EV_PLAIN, 68, 1, true, 0, 1},
    {"reserved", EV_U8, EV_RESERVED, 69, 3, false, 0, 0},
};

static const crew_row seat_given_rows[] = {
    {"asked", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"goal", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"account", EV_U64, EV_PLAIN, 24, 1, true, 1, INT64_MAX},
    {"person", EV_U64, EV_PLAIN, 32, 1, true, 1, INT64_MAX},
    {"goes_on", EV_U64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"purse", EV_U64, EV_PLAIN, 48, 1, true, 0, INT64_MAX},
    {"reserved_amount", EV_U64, EV_PLAIN, 56, 1, true, 0, INT64_MAX},
    {"expected_ppm", EV_U32, EV_PLAIN, 64, 1, false, 0, 0},
    {"model_bytes", EV_U16, EV_TAIL_PART, 68, 1, true, 1, 64},
    {"job", EV_U8, EV_PLAIN, 70, 1, true, 1, 32},
    {"work_class", EV_U8, EV_PLAIN, 71, 1, true, 1, 2},
    {"program", EV_U8, EV_PLAIN, 72, 1, true, 1, 32},
    {"rung", EV_U8, EV_PLAIN, 73, 1, true, 0, 7},
    {"effort", EV_U8, EV_PLAIN, 74, 1, true, 0, 5},
    {"reason", EV_U8, EV_PLAIN, 75, 1, true, 1, 6},
    {"own_work", EV_U8, EV_PLAIN, 76, 1, true, 0, 1},
    {"reserved", EV_U8, EV_RESERVED, 77, 3, false, 0, 0},
};

static const crew_row seat_waits_rows[] = {
    {"asked", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"account", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"until_us", EV_I64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"reason", EV_U8, EV_PLAIN, 24, 1, true, 1, 16},
    {"reserved", EV_U8, EV_RESERVED, 25, 7, false, 0, 0},
};

static const crew_row seat_still_rows[] = {
    {"step.seq", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"step.cluster", EV_U32, EV_PLAIN, 8, 1, true, 1, UINT32_MAX},
    {"step.epoch", EV_U32, EV_PLAIN, 12, 1, true, 1, UINT32_MAX},
    {"asked", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"until_us", EV_I64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"state", EV_U8, EV_PLAIN, 32, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 33, 7, false, 0, 0},
};

static const crew_row seat_ended_rows[] = {
    {"run", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"asked", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"account", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"resets_us", EV_I64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"tokens", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"seconds", EV_U32, EV_PLAIN, 40, 1, false, 0, 0},
    {"verdict", EV_U8, EV_PLAIN, 44, 1, true, 1, 13},
    {"item_end", EV_U8, EV_PLAIN, 45, 1, true, 1, 7},
    {"worst_origin", EV_U8, EV_PLAIN, 46, 1, true, 1, 4},
    {"resting", EV_U8, EV_PLAIN, 47, 1, true, 0, 1},
};

static const crew_row seat_cost_rows[] = {
    {"run", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"goal", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"account", EV_U64, EV_PLAIN, 24, 1, true, 1, INT64_MAX},
    {"fresh_tokens", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"cache_read_tokens", EV_U64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"cache_write_short_tokens", EV_U64, EV_PLAIN, 48, 1, true, 0, INT64_MAX},
    {"cache_write_long_tokens", EV_U64, EV_PLAIN, 56, 1, true, 0, INT64_MAX},
    {"out_tokens", EV_U64, EV_PLAIN, 64, 1, true, 0, INT64_MAX},
    {"list_price", EV_U64, EV_PLAIN, 72, 1, true, 0, INT64_MAX},
    {"money_paid", EV_U64, EV_PLAIN, 80, 1, true, 0, INT64_MAX},
    {"share_ppm", EV_U32, EV_PLAIN, 88, 1, false, 0, 0},
    {"known", EV_U8, EV_PLAIN, 92, 1, true, 0, 15},
    {"reserved", EV_U8, EV_RESERVED, 93, 3, false, 0, 0},
};

static const crew_row goal_priced_rows[] = {
    {"goal", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"person", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"price_ppm", EV_U32, EV_PLAIN, 16, 1, false, 0, 0},
    {"reserved", EV_U8, EV_RESERVED, 20, 4, false, 0, 0},
};

static const crew_row goal_over_rows[] = {
    {"goal", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"used_ppm", EV_U32, EV_PLAIN, 8, 1, false, 0, 0},
    {"price_ppm", EV_U32, EV_PLAIN, 12, 1, false, 0, 0},
};

static const crew_row work_judged_rows[] = {
    {"run", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"item", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"judging_run", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"findings", EV_U16, EV_PLAIN, 24, 1, false, 0, 0},
    {"right", EV_U16, EV_PLAIN, 26, 1, false, 0, 0},
    {"judge", EV_U8, EV_PLAIN, 28, 1, true, 1, 5},
    {"result", EV_U8, EV_PLAIN, 29, 1, true, 1, 5},
    {"reserved", EV_U8, EV_RESERVED, 30, 2, false, 0, 0},
};

static const crew_row exam_done_rows[] = {
    {"exam_digest", EV_U8, EV_PLAIN, 0, 32, false, 0, 0},
    {"tokens", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"list_price", EV_U64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"seconds", EV_U32, EV_PLAIN, 48, 1, false, 0, 0},
    {"right", EV_U16, EV_PLAIN, 52, 1, false, 0, 0},
    {"asked", EV_U16, EV_PLAIN, 54, 1, true, 1, UINT16_MAX},
    {"job", EV_U8, EV_PLAIN, 56, 1, true, 1, 32},
    {"program", EV_U8, EV_PLAIN, 57, 1, true, 1, 32},
    {"effort", EV_U8, EV_PLAIN, 58, 1, true, 0, 5},
    {"vendor", EV_U8, EV_PLAIN, 59, 1, true, 1, 32},
    {"model_bytes", EV_U16, EV_TAIL_PART, 60, 1, true, 1, 64},
    {"reserved", EV_U8, EV_RESERVED, 62, 2, false, 0, 0},
};

static const crew_row brief_given_rows[] = {
    {"run", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"records", EV_U64, EV_PLAIN, 8, 6, false, 0, 0},
    {"bytes", EV_U16, EV_PLAIN, 56, 1, false, 0, 0},
    {"group", EV_U8, EV_PLAIN, 58, 1, true, 1, 2},
    {"count", EV_U8, EV_PLAIN, 59, 1, true, 0, 6},
    {"reserved", EV_U8, EV_RESERVED, 60, 4, false, 0, 0},
};

static const crew_layout layouts[] = {
    {"work.crew_asked", crew_asked_rows, sizeof crew_asked_rows / sizeof crew_asked_rows[0], 56, 512},
    {"work.crew_answered", crew_answered_rows, sizeof crew_answered_rows / sizeof crew_answered_rows[0], 24, 0},
    {"work.account_added", account_added_rows, sizeof account_added_rows / sizeof account_added_rows[0], 40, 104},
    {"work.account_changed", account_changed_rows, sizeof account_changed_rows / sizeof account_changed_rows[0], 32, 0},
    {"work.account_lent", account_lent_rows, sizeof account_lent_rows / sizeof account_lent_rows[0], 48, 0},
    {"work.account_bound", account_bound_rows, sizeof account_bound_rows / sizeof account_bound_rows[0], 32, 0},
    {"work.vendor_rule", vendor_rule_rows, sizeof vendor_rule_rows / sizeof vendor_rule_rows[0], 56, 0},
    {"work.limit_seen", limit_seen_rows, sizeof limit_seen_rows / sizeof limit_seen_rows[0], 56, 0},
    {"work.pace_changed", pace_changed_rows, sizeof pace_changed_rows / sizeof pace_changed_rows[0], 48, 0},
    {"work.reset_held", reset_held_rows, sizeof reset_held_rows / sizeof reset_held_rows[0], 32, 0},
    {"work.purse_set", purse_set_rows, sizeof purse_set_rows / sizeof purse_set_rows[0], 56, 0},
    {"work.purse_used", purse_used_rows, sizeof purse_used_rows / sizeof purse_used_rows[0], 40, 0},
    {"work.purse_shut", purse_shut_rows, sizeof purse_shut_rows / sizeof purse_shut_rows[0], 32, 0},
    {"work.role_set", role_set_rows, sizeof role_set_rows / sizeof role_set_rows[0], 24, 64},
    {"work.seat_asked", seat_asked_rows, sizeof seat_asked_rows / sizeof seat_asked_rows[0], 72, 0},
    {"work.seat_given", seat_given_rows, sizeof seat_given_rows / sizeof seat_given_rows[0], 80, 64},
    {"work.seat_waits", seat_waits_rows, sizeof seat_waits_rows / sizeof seat_waits_rows[0], 32, 0},
    {"work.seat_still", seat_still_rows, sizeof seat_still_rows / sizeof seat_still_rows[0], 40, 0},
    {"work.seat_ended", seat_ended_rows, sizeof seat_ended_rows / sizeof seat_ended_rows[0], 48, 0},
    {"work.seat_cost", seat_cost_rows, sizeof seat_cost_rows / sizeof seat_cost_rows[0], 96, 0},
    {"work.goal_priced", goal_priced_rows, sizeof goal_priced_rows / sizeof goal_priced_rows[0], 24, 0},
    {"work.goal_over", goal_over_rows, sizeof goal_over_rows / sizeof goal_over_rows[0], 16, 0},
    {"work.judged", work_judged_rows, sizeof work_judged_rows / sizeof work_judged_rows[0], 32, 0},
    {"work.exam_done", exam_done_rows, sizeof exam_done_rows / sizeof exam_done_rows[0], 64, 64},
    {"work.brief_given", brief_given_rows, sizeof brief_given_rows / sizeof brief_given_rows[0], 64, 0},
};

static void expect_row(ctest_t *test, const ev_field *field, const crew_row *want) {
    CHECK_EQ_STR(test, field->name, want->name);
    CHECK_EQ_I64(test, field->scalar, want->scalar);
    CHECK_EQ_I64(test, field->role, want->role);
    CHECK_EQ_U64(test, field->offset, want->offset);
    CHECK_EQ_U64(test, field->count, want->count);
    CHECK_EQ_I64(test, field->bounded, want->bounded);
    CHECK_EQ_I64(test, field->low, want->low);
    CHECK_EQ_I64(test, field->high, want->high);
}

static void t_the_layouts_are_those_of_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof layouts / sizeof layouts[0], CREW_WORK_OWN_ENTRIES);
    for (size_t index = 0; index < sizeof layouts / sizeof layouts[0]; index++) {
        const crew_layout *want = &layouts[index];
        const ev_entry *entry = crew_work_catalog.entries[index];
        CHECK_EQ_STR(test, entry->name, want->name);
        CHECK_EQ_U64(test, entry->fixed_bytes, want->fixed_bytes);
        CHECK_EQ_I64(test, entry->tail, want->tail_bytes > 0 ? EV_TAIL_TEXT : EV_TAIL_NONE);
        CHECK_EQ_U64(test, entry->tail_max_bytes, want->tail_bytes);
        CHECK_EQ_U64(test, entry->field_count, want->row_count);
        for (size_t place = 0; place < want->row_count && place < entry->field_count; place++) {
            expect_row(test, &entry->fields[place], &want->rows[place]);
        }
    }
}

static void t_every_entry_can_be_folded_by_a_shared_book(ctest_t *test) {
    for (size_t index = 0; index < CREW_WORK_OWN_ENTRIES; index++) {
        CHECK_EQ_I64(test, crew_work_catalog.entries[index]->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, crew_work_catalog.entries[index]->use, EV_CONSUMED);
    }
}

CTEST_SUITE("crew_rows",
            {"the_layouts_are_those_of_the_plan", t_the_layouts_are_those_of_the_plan},
            {"every_entry_can_be_folded_by_a_shared_book", t_every_entry_can_be_folded_by_a_shared_book})
