#include "lib/mod/explore/catalog/explore_catalog.h"

static const ev_field explore_target_fields[] = {
    {.name = "version", .scalar = EV_U64, .offset = offsetof(explore_target, version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "good_version", .scalar = EV_U64, .offset = offsetof(explore_target, good_version), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "told", .scalar = EV_U64, .offset = offsetof(explore_target, told), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "app_first", .scalar = EV_U64, .offset = offsetof(explore_target, app_first), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "screens_first", .scalar = EV_U64, .offset = offsetof(explore_target, screens_first), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "app_digest", .scalar = EV_U8, .offset = offsetof(explore_target, app_digest), .count = EXPLORE_DIGEST_BYTES},
    {.name = "screens_digest", .scalar = EV_U8, .offset = offsetof(explore_target, screens_digest), .count = EXPLORE_DIGEST_BYTES},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_target, target), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(explore_target, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "weight", .scalar = EV_U32, .offset = offsetof(explore_target, weight), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(explore_target, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = EXPLORE_NAME_MOST},
    {.name = "rank", .scalar = EV_U8, .offset = offsetof(explore_target, rank), .count = 1,
     .bounded = true, .low = EXPLORE_RANK_NEW, .high = EXPLORE_RANK_REST},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(explore_target, kind), .count = 1,
     .bounded = true, .low = EXPLORE_KIND_EXPLORER, .high = EXPLORE_KIND_ROOM},
    {.name = "is_on", .scalar = EV_U8, .offset = offsetof(explore_target, is_on), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "live", .scalar = EV_U8, .offset = offsetof(explore_target, live), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(explore_target, why), .count = 1,
     .bounded = true, .low = EXPLORE_TARGET_FIRST_SEEN, .high = EXPLORE_WHY_ROOM},
    {.name = "aim", .scalar = EV_U8, .offset = offsetof(explore_target, aim), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(explore_target, spare), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_tally_fields[] = {
    {.name = "version", .scalar = EV_U64, .offset = offsetof(explore_tally, version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "steps", .scalar = EV_U64, .offset = offsetof(explore_tally, steps), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "processor_ms", .scalar = EV_U64, .offset = offsetof(explore_tally, processor_ms), .count = 1},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_tally, target), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "hour", .scalar = EV_U32, .offset = offsetof(explore_tally, hour), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "pieces", .scalar = EV_U32, .offset = offsetof(explore_tally, pieces), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "rechecks", .scalar = EV_U32, .offset = offsetof(explore_tally, rechecks), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "dropped", .scalar = EV_U32, .offset = offsetof(explore_tally, dropped), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "failed", .scalar = EV_U32, .offset = offsetof(explore_tally, failed), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "fresh", .scalar = EV_U32, .offset = offsetof(explore_tally, fresh), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "finds", .scalar = EV_U32, .offset = offsetof(explore_tally, finds), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "screens_seen", .scalar = EV_U32, .offset = offsetof(explore_tally, screens_seen), .count = 1},
    {.name = "screens_all", .scalar = EV_U32, .offset = offsetof(explore_tally, screens_all), .count = 1},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(explore_tally, node), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "list_full", .scalar = EV_U8, .offset = offsetof(explore_tally, list_full), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(explore_tally, spare), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "dull_pieces", .scalar = EV_U32, .offset = offsetof(explore_tally, dull_pieces), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
};

static const ev_field explore_judged_row_fields[] = {
    {.name = "rule_part", .scalar = EV_U64, .offset = offsetof(explore_judged_row, rule_part), .count = 1},
    {.name = "times", .scalar = EV_U32, .offset = offsetof(explore_judged_row, times), .count = 1},
    {.name = "rule_number", .scalar = EV_U16, .offset = offsetof(explore_judged_row, rule_number), .count = 1,
     .bounded = true, .low = 0, .high = EXPLORE_RULE_NUMBER_MOST},
    {.name = "rule_family", .scalar = EV_U8, .offset = offsetof(explore_judged_row, rule_family), .count = 1,
     .bounded = true, .low = EXPLORE_FAMILY_PLATFORM, .high = EXPLORE_FAMILY_ROOM},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(explore_judged_row, state), .count = 1,
     .bounded = true, .low = EXPLORE_RULE_LOOKED, .high = EXPLORE_RULE_NOT_COUNTED},
};

static const ev_field explore_judged_fields[] = {
    {.name = "version", .scalar = EV_U64, .offset = offsetof(explore_judged, version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_judged, target), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "hour", .scalar = EV_U32, .offset = offsetof(explore_judged, hour), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(explore_judged, count), .count = 1,
     .bounded = true, .low = 1, .high = EXPLORE_JUDGED_MOST},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(explore_judged, node), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(explore_judged, spare), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_found_fields[] = {
    {.name = "version", .scalar = EV_U64, .offset = offsetof(explore_found, version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "seed", .scalar = EV_U64, .offset = offsetof(explore_found, seed), .count = 1},
    {.name = "cause", .scalar = EV_U64, .offset = offsetof(explore_found, cause), .count = 1},
    {.name = "rule_part", .scalar = EV_U64, .offset = offsetof(explore_found, rule_part), .count = 1},
    {.name = "spent_ms", .scalar = EV_U64, .offset = offsetof(explore_found, spent_ms), .count = 1},
    {.name = "app_digest", .scalar = EV_U8, .offset = offsetof(explore_found, app_digest), .count = EXPLORE_DIGEST_BYTES},
    {.name = "screens_digest", .scalar = EV_U8, .offset = offsetof(explore_found, screens_digest), .count = EXPLORE_DIGEST_BYTES},
    {.name = "old_digest", .scalar = EV_U8, .offset = offsetof(explore_found, old_digest), .count = EXPLORE_DIGEST_BYTES},
    {.name = "list_digest", .scalar = EV_U8, .offset = offsetof(explore_found, list_digest), .count = EXPLORE_DIGEST_BYTES},
    {.name = "list_bytes", .scalar = EV_U32, .offset = offsetof(explore_found, list_bytes), .count = 1, .bounded = true, .low = 1, .high = EXPLORE_LIST_MOST},
    {.name = "steps", .scalar = EV_U32, .offset = offsetof(explore_found, steps), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "generator", .scalar = EV_U32, .offset = offsetof(explore_found, generator), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_found, target), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(explore_found, node), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "rule_number", .scalar = EV_U16, .offset = offsetof(explore_found, rule_number), .count = 1,
     .bounded = true, .low = 0, .high = EXPLORE_RULE_NUMBER_MOST},
    {.name = "rule_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(explore_found, rule_bytes), .count = 1,
     .bounded = true, .low = 1, .high = EXPLORE_RULE_MOST},
    {.name = "rule_family", .scalar = EV_U8, .offset = offsetof(explore_found, rule_family), .count = 1,
     .bounded = true, .low = EXPLORE_FAMILY_PLATFORM, .high = EXPLORE_FAMILY_ROOM},
    {.name = "way", .scalar = EV_U8, .offset = offsetof(explore_found, way), .count = 1, .bounded = true, .low = EXPLORE_WAY_USED, .high = EXPLORE_WAY_ROOM},
};

static const ev_field explore_checked_fields[] = {
    {.name = "find", .scalar = EV_U64, .offset = offsetof(explore_checked, find), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "cause", .scalar = EV_U64, .offset = offsetof(explore_checked, cause), .count = 1},
    {.name = "processor_ms", .scalar = EV_U64, .offset = offsetof(explore_checked, processor_ms), .count = 1},
    {.name = "list_digest", .scalar = EV_U8, .offset = offsetof(explore_checked, list_digest), .count = EXPLORE_DIGEST_BYTES},
    {.name = "list_bytes", .scalar = EV_U32, .offset = offsetof(explore_checked, list_bytes), .count = 1, .bounded = true, .low = 0, .high = EXPLORE_LIST_MOST},
    {.name = "steps", .scalar = EV_U32, .offset = offsetof(explore_checked, steps), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(explore_checked, node), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "runs", .scalar = EV_U8, .offset = offsetof(explore_checked, runs), .count = 1, .bounded = true, .low = 0, .high = EXPLORE_RUNS_ROOM},
    {.name = "came_back", .scalar = EV_U8, .offset = offsetof(explore_checked, came_back), .count = 1, .bounded = true, .low = 0, .high = EXPLORE_RUNS_ROOM},
    {.name = "end", .scalar = EV_U8, .offset = offsetof(explore_checked, end), .count = 1,
     .bounded = true, .low = EXPLORE_END_ALL_RUNS, .high = EXPLORE_END_FAILED},
    {.name = "finished", .scalar = EV_U8, .offset = offsetof(explore_checked, finished), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(explore_checked, spare), .count = 2, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_case_opened_fields[] = {
    {.name = "find", .scalar = EV_U64, .offset = offsetof(explore_case_opened, find), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "checked", .scalar = EV_U64, .offset = offsetof(explore_case_opened, checked), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "cause", .scalar = EV_U64, .offset = offsetof(explore_case_opened, cause), .count = 1},
    {.name = "version", .scalar = EV_U64, .offset = offsetof(explore_case_opened, version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "good_version", .scalar = EV_U64, .offset = offsetof(explore_case_opened, good_version), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "before", .scalar = EV_U64, .offset = offsetof(explore_case_opened, before), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "found_us", .scalar = EV_I64, .offset = offsetof(explore_case_opened, found_us), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "rule_part", .scalar = EV_U64, .offset = offsetof(explore_case_opened, rule_part), .count = 1},
    {.name = "list_digest", .scalar = EV_U8, .offset = offsetof(explore_case_opened, list_digest), .count = EXPLORE_DIGEST_BYTES},
    {.name = "list_bytes", .scalar = EV_U32, .offset = offsetof(explore_case_opened, list_bytes), .count = 1,
     .bounded = true, .low = 1, .high = EXPLORE_LIST_MOST},
    {.name = "steps_before", .scalar = EV_U32, .offset = offsetof(explore_case_opened, steps_before), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "steps", .scalar = EV_U32, .offset = offsetof(explore_case_opened, steps), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_case_opened, target), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(explore_case_opened, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "place", .scalar = EV_U32, .offset = offsetof(explore_case_opened, place), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "limit", .scalar = EV_U32, .offset = offsetof(explore_case_opened, limit), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "users", .scalar = EV_U32, .offset = offsetof(explore_case_opened, users), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "rule_number", .scalar = EV_U16, .offset = offsetof(explore_case_opened, rule_number), .count = 1,
     .bounded = true, .low = 0, .high = EXPLORE_RULE_NUMBER_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(explore_case_opened, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = EXPLORE_NAME_MOST},
    {.name = "rule_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(explore_case_opened, rule_bytes), .count = 1,
     .bounded = true, .low = 1, .high = EXPLORE_RULE_MOST},
    {.name = "rule_family", .scalar = EV_U8, .offset = offsetof(explore_case_opened, rule_family), .count = 1,
     .bounded = true, .low = EXPLORE_FAMILY_PLATFORM, .high = EXPLORE_FAMILY_ROOM},
    {.name = "way", .scalar = EV_U8, .offset = offsetof(explore_case_opened, way), .count = 1,
     .bounded = true, .low = EXPLORE_WAY_USED, .high = EXPLORE_WAY_ROOM},
    {.name = "about", .scalar = EV_U8, .offset = offsetof(explore_case_opened, about), .count = 1,
     .bounded = true, .low = EXPLORE_ABOUT_PRODUCT, .high = EXPLORE_ABOUT_SIMULATION},
    {.name = "runs", .scalar = EV_U8, .offset = offsetof(explore_case_opened, runs), .count = 1, .bounded = true, .low = 1, .high = EXPLORE_RUNS_ROOM},
    {.name = "came_back", .scalar = EV_U8, .offset = offsetof(explore_case_opened, came_back), .count = 1,
     .bounded = true, .low = 0, .high = EXPLORE_RUNS_ROOM},
    {.name = "finished", .scalar = EV_U8, .offset = offsetof(explore_case_opened, finished), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(explore_case_opened, spare), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_case_seen_fields[] = {
    {.name = "case_number", .scalar = EV_U64, .offset = offsetof(explore_case_seen, case_number), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "version", .scalar = EV_U64, .offset = offsetof(explore_case_seen, version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "cause", .scalar = EV_U64, .offset = offsetof(explore_case_seen, cause), .count = 1},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_case_seen, target), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(explore_case_seen, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "times", .scalar = EV_U32, .offset = offsetof(explore_case_seen, times), .count = 1,
     .bounded = true, .low = EXPLORE_SEEN_LEAST, .high = UINT32_MAX},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(explore_case_seen, spare), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_case_closed_fields[] = {
    {.name = "case_number", .scalar = EV_U64, .offset = offsetof(explore_case_closed, case_number), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "version", .scalar = EV_U64, .offset = offsetof(explore_case_closed, version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "cause", .scalar = EV_U64, .offset = offsetof(explore_case_closed, cause), .count = 1},
    {.name = "app_first", .scalar = EV_U64, .offset = offsetof(explore_case_closed, app_first), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "screens_first", .scalar = EV_U64, .offset = offsetof(explore_case_closed, screens_first), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "good_version", .scalar = EV_U64, .offset = offsetof(explore_case_closed, good_version), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(explore_case_closed, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(explore_case_closed, item.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(explore_case_closed, item.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "said", .scalar = EV_U64, .offset = offsetof(explore_case_closed, said), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_case_closed, target), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(explore_case_closed, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(explore_case_closed, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(explore_case_closed, how), .count = 1,
     .bounded = true, .low = EXPLORE_HOW_REPAIRED, .high = EXPLORE_HOW_ROOM},
    {.name = "quiet", .scalar = EV_U8, .offset = offsetof(explore_case_closed, quiet), .count = 1,
     .bounded = true, .low = EXPLORE_QUIET_UNTIL_NEWER, .high = EXPLORE_QUIET_UNTIL_A_PERSON},
    {.name = "spare", .scalar = EV_U16, .offset = offsetof(explore_case_closed, spare), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_rule_changed_fields[] = {
    {.name = "rule_part", .scalar = EV_U64, .offset = offsetof(explore_rule_changed, rule_part), .count = 1},
    {.name = "counted", .scalar = EV_U64, .offset = offsetof(explore_rule_changed, counted), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "said", .scalar = EV_U64, .offset = offsetof(explore_rule_changed, said), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "find", .scalar = EV_U64, .offset = offsetof(explore_rule_changed, find), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_rule_changed, target), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(explore_rule_changed, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "rule_number", .scalar = EV_U16, .offset = offsetof(explore_rule_changed, rule_number), .count = 1,
     .bounded = true, .low = 0, .high = EXPLORE_RULE_NUMBER_MOST},
    {.name = "rule_family", .scalar = EV_U8, .offset = offsetof(explore_rule_changed, rule_family), .count = 1,
     .bounded = true, .low = EXPLORE_FAMILY_PLATFORM, .high = EXPLORE_FAMILY_ROOM},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(explore_rule_changed, state), .count = 1,
     .bounded = true, .low = EXPLORE_STATE_TRIAL, .high = EXPLORE_STATE_OFF},
    {.name = "state_before", .scalar = EV_U8, .offset = offsetof(explore_rule_changed, state_before), .count = 1,
     .bounded = true, .low = EXPLORE_STATE_TRIAL, .high = EXPLORE_STATE_OFF},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(explore_rule_changed, why), .count = 1,
     .bounded = true, .low = EXPLORE_CHANGE_ENOUGH, .high = EXPLORE_WHY_ROOM},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(explore_rule_changed, spare), .count = 2, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_paused_fields[] = {
    {.name = "case_number", .scalar = EV_U64, .offset = offsetof(explore_paused, case_number), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "said", .scalar = EV_U64, .offset = offsetof(explore_paused, said), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_paused, target), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(explore_paused, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "cases", .scalar = EV_U32, .offset = offsetof(explore_paused, cases), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "limit", .scalar = EV_U32, .offset = offsetof(explore_paused, limit), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "is_on", .scalar = EV_U8, .offset = offsetof(explore_paused, is_on), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(explore_paused, why), .count = 1,
     .bounded = true, .low = EXPLORE_PAUSE_LIMIT, .high = EXPLORE_WHY_ROOM},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(explore_paused, spare), .count = 6, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_limit_set_fields[] = {
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(explore_limit_set, answer_to), .count = 1},
    {.name = "limit", .scalar = EV_U32, .offset = offsetof(explore_limit_set, limit), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(explore_limit_set, person), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(explore_limit_set, caller), .count = 1,
     .bounded = true, .low = EXPLORE_CALLER_PERSON, .high = EXPLORE_CALLER_PERSON},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(explore_limit_set, spare), .count = 7, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_version_told_fields[] = {
    {.name = "source", .scalar = EV_U64, .offset = offsetof(explore_version_told, source), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "good_version", .scalar = EV_U64, .offset = offsetof(explore_version_told, good_version), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "app_digest", .scalar = EV_U8, .offset = offsetof(explore_version_told, app_digest), .count = EXPLORE_DIGEST_BYTES},
    {.name = "screens_digest", .scalar = EV_U8, .offset = offsetof(explore_version_told, screens_digest), .count = EXPLORE_DIGEST_BYTES},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(explore_version_told, project), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(explore_version_told, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = EXPLORE_NAME_MOST},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(explore_version_told, kind), .count = 1, .bounded = true, .low = 0, .high = EXPLORE_KIND_ROOM},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(explore_version_told, what), .count = 1,
     .bounded = true, .low = EXPLORE_TOLD_CHANGED, .high = EXPLORE_TOLD_SCREENS},
    {.name = "has_screen", .scalar = EV_U8, .offset = offsetof(explore_version_told, has_screen), .count = 1,
     .bounded = true, .low = EXPLORE_SCREEN_NOT_KNOWN, .high = EXPLORE_SCREEN_YES},
    {.name = "source_system", .scalar = EV_U8, .offset = offsetof(explore_version_told, source_system), .count = 1,
     .bounded = true, .low = EXPLORE_SOURCE_NONE, .high = EXPLORE_SOURCE_ROOM},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(explore_version_told, spare), .count = 6, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_found_again_fields[] = {
    {.name = "version", .scalar = EV_U64, .offset = offsetof(explore_found_again, version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "cause", .scalar = EV_U64, .offset = offsetof(explore_found_again, cause), .count = 1},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_found_again, target), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "hour", .scalar = EV_U32, .offset = offsetof(explore_found_again, hour), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "times", .scalar = EV_U32, .offset = offsetof(explore_found_again, times), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(explore_found_again, node), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "spare", .scalar = EV_U16, .offset = offsetof(explore_found_again, spare), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_rule_named_fields[] = {
    {.name = "rule_part", .scalar = EV_U64, .offset = offsetof(explore_rule_named, rule_part), .count = 1},
    {.name = "version", .scalar = EV_U64, .offset = offsetof(explore_rule_named, version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_rule_named, target), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "rule_number", .scalar = EV_U16, .offset = offsetof(explore_rule_named, rule_number), .count = 1,
     .bounded = true, .low = 0, .high = EXPLORE_RULE_NUMBER_MOST},
    {.name = "rule_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(explore_rule_named, rule_bytes), .count = 1,
     .bounded = true, .low = 1, .high = EXPLORE_RULE_MOST},
    {.name = "sentence_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(explore_rule_named, sentence_bytes), .count = 1,
     .bounded = true, .low = 0, .high = EXPLORE_SENTENCE_MOST},
    {.name = "rule_family", .scalar = EV_U8, .offset = offsetof(explore_rule_named, rule_family), .count = 1,
     .bounded = true, .low = EXPLORE_FAMILY_PLATFORM, .high = EXPLORE_FAMILY_ROOM},
    {.name = "ended", .scalar = EV_U8, .offset = offsetof(explore_rule_named, ended), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "cut", .scalar = EV_U8, .offset = offsetof(explore_rule_named, cut), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(explore_rule_named, spare), .count = 3, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_rule_said_fields[] = {
    {.name = "rule_part", .scalar = EV_U64, .offset = offsetof(explore_rule_said, rule_part), .count = 1},
    {.name = "case_number", .scalar = EV_U64, .offset = offsetof(explore_rule_said, case_number), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(explore_rule_said, answer_to), .count = 1},
    {.name = "reason_bytes", .scalar = EV_U64, .offset = offsetof(explore_rule_said, reason_bytes), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "reason_digest", .scalar = EV_U8, .offset = offsetof(explore_rule_said, reason_digest), .count = EXPLORE_DIGEST_BYTES},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_rule_said, target), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(explore_rule_said, person), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "rule_number", .scalar = EV_U16, .offset = offsetof(explore_rule_said, rule_number), .count = 1,
     .bounded = true, .low = 0, .high = EXPLORE_RULE_NUMBER_MOST},
    {.name = "rule_family", .scalar = EV_U8, .offset = offsetof(explore_rule_said, rule_family), .count = 1,
     .bounded = true, .low = 0, .high = EXPLORE_FAMILY_ROOM},
    {.name = "say", .scalar = EV_U8, .offset = offsetof(explore_rule_said, say), .count = 1,
     .bounded = true, .low = EXPLORE_SAY_LIVE, .high = EXPLORE_SAY_RIGHT},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(explore_rule_said, caller), .count = 1,
     .bounded = true, .low = EXPLORE_CALLER_PERSON, .high = EXPLORE_CALLER_PROGRAM},
    {.name = "reason_seal", .scalar = EV_U8, .offset = offsetof(explore_rule_said, reason_seal), .count = 1},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(explore_rule_said, spare), .count = 2, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_switched_fields[] = {
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(explore_switched, answer_to), .count = 1},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_switched, target), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(explore_switched, person), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "is_on", .scalar = EV_U8, .offset = offsetof(explore_switched, is_on), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(explore_switched, caller), .count = 1,
     .bounded = true, .low = EXPLORE_CALLER_PERSON, .high = EXPLORE_CALLER_PROGRAM},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(explore_switched, spare), .count = 6, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_refused_fields[] = {
    {.name = "about", .scalar = EV_U64, .offset = offsetof(explore_refused, about), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "cause", .scalar = EV_U64, .offset = offsetof(explore_refused, cause), .count = 1},
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(explore_refused, answer_to), .count = 1},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_refused, target), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(explore_refused, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(explore_refused, what), .count = 1, .bounded = true, .low = 0, .high = EXPLORE_ENTRIES - 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(explore_refused, reason), .count = 1,
     .bounded = true, .low = EXPLORE_REFUSED_LIST_FULL, .high = EXPLORE_REFUSED_ROOM},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(explore_refused, spare), .count = 6, .bounded = true, .low = 0, .high = 0},
};

static const ev_field explore_rested_fields[] = {
    {.name = "version", .scalar = EV_U64, .offset = offsetof(explore_rested, version), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(explore_rested, until_us), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "target", .scalar = EV_U32, .offset = offsetof(explore_rested, target), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "code", .scalar = EV_I32, .offset = offsetof(explore_rested, code), .count = 1},
    {.name = "node", .scalar = EV_U16, .offset = offsetof(explore_rested, node), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "failed", .scalar = EV_U16, .offset = offsetof(explore_rested, failed), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(explore_rested, why), .count = 1,
     .bounded = true, .low = EXPLORE_REST_FAILED, .high = EXPLORE_WHY_ROOM},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(explore_rested, spare), .count = 3, .bounded = true, .low = 0, .high = 0},
};

const ev_entry explore_target_entry = {
    .name = "explore.target", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_target),
    .fields = explore_target_fields, .field_count = sizeof explore_target_fields / sizeof explore_target_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EXPLORE_NAME_MOST};

const ev_entry explore_tally_entry = {
    .name = "explore.tally", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_tally),
    .fields = explore_tally_fields, .field_count = sizeof explore_tally_fields / sizeof explore_tally_fields[0]};

const ev_entry explore_judged_entry = {
    .name = "explore.judged", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_judged),
    .fields = explore_judged_fields, .field_count = sizeof explore_judged_fields / sizeof explore_judged_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = EXPLORE_JUDGED_MOST * sizeof(explore_judged_row), .tail_record_bytes = sizeof(explore_judged_row),
    .tail_fields = explore_judged_row_fields, .tail_field_count = sizeof explore_judged_row_fields / sizeof explore_judged_row_fields[0]};

const ev_entry explore_found_entry = {
    .name = "explore.found", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_found),
    .fields = explore_found_fields, .field_count = sizeof explore_found_fields / sizeof explore_found_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EXPLORE_RULE_MOST};

const ev_entry explore_checked_entry = {
    .name = "explore.checked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_checked),
    .fields = explore_checked_fields, .field_count = sizeof explore_checked_fields / sizeof explore_checked_fields[0]};

const ev_entry explore_case_opened_entry = {
    .name = "explore.case_opened", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_case_opened),
    .fields = explore_case_opened_fields, .field_count = sizeof explore_case_opened_fields / sizeof explore_case_opened_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EXPLORE_NAME_MOST + EXPLORE_RULE_MOST};

const ev_entry explore_case_seen_entry = {
    .name = "explore.case_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_case_seen),
    .fields = explore_case_seen_fields, .field_count = sizeof explore_case_seen_fields / sizeof explore_case_seen_fields[0]};

const ev_entry explore_case_closed_entry = {
    .name = "explore.case_closed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_case_closed),
    .fields = explore_case_closed_fields, .field_count = sizeof explore_case_closed_fields / sizeof explore_case_closed_fields[0]};

const ev_entry explore_rule_changed_entry = {
    .name = "explore.rule_changed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_rule_changed),
    .fields = explore_rule_changed_fields, .field_count = sizeof explore_rule_changed_fields / sizeof explore_rule_changed_fields[0]};

const ev_entry explore_paused_entry = {
    .name = "explore.paused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_paused),
    .fields = explore_paused_fields, .field_count = sizeof explore_paused_fields / sizeof explore_paused_fields[0]};

const ev_entry explore_limit_set_entry = {
    .name = "explore.limit_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_limit_set),
    .fields = explore_limit_set_fields, .field_count = sizeof explore_limit_set_fields / sizeof explore_limit_set_fields[0]};

const ev_entry explore_version_told_entry = {
    .name = "explore.version_told", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_version_told),
    .fields = explore_version_told_fields, .field_count = sizeof explore_version_told_fields / sizeof explore_version_told_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EXPLORE_NAME_MOST};

const ev_entry explore_found_again_entry = {
    .name = "explore.found_again", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_found_again),
    .fields = explore_found_again_fields, .field_count = sizeof explore_found_again_fields / sizeof explore_found_again_fields[0]};

const ev_entry explore_rule_named_entry = {
    .name = "explore.rule_named", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_rule_named),
    .fields = explore_rule_named_fields, .field_count = sizeof explore_rule_named_fields / sizeof explore_rule_named_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EXPLORE_RULE_MOST + EXPLORE_SENTENCE_MOST};

const ev_entry explore_rule_said_entry = {
    .name = "explore.rule_said", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_rule_said),
    .fields = explore_rule_said_fields, .field_count = sizeof explore_rule_said_fields / sizeof explore_rule_said_fields[0]};

const ev_entry explore_switched_entry = {
    .name = "explore.switched", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_switched),
    .fields = explore_switched_fields, .field_count = sizeof explore_switched_fields / sizeof explore_switched_fields[0]};

const ev_entry explore_refused_entry = {
    .name = "explore.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_refused),
    .fields = explore_refused_fields, .field_count = sizeof explore_refused_fields / sizeof explore_refused_fields[0]};

const ev_entry explore_rested_entry = {
    .name = "explore.rested", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(explore_rested),
    .fields = explore_rested_fields, .field_count = sizeof explore_rested_fields / sizeof explore_rested_fields[0]};

static const ev_entry *const explore_entries[] = {
    &explore_target_entry,
    &explore_tally_entry,
    &explore_judged_entry,
    &explore_found_entry,
    &explore_checked_entry,
    &explore_case_opened_entry,
    &explore_case_seen_entry,
    &explore_case_closed_entry,
    &explore_rule_changed_entry,
    &explore_paused_entry,
    &explore_limit_set_entry,
    &explore_version_told_entry,
    &explore_found_again_entry,
    &explore_rule_named_entry,
    &explore_rule_said_entry,
    &explore_switched_entry,
    &explore_refused_entry,
    &explore_rested_entry,
};

const ev_catalog explore_library = {
    .name = "explore",
    .scope = EV_SCOPE_LIBRARY,
    .entries = explore_entries,
    .entry_count = sizeof explore_entries / sizeof explore_entries[0],
};
