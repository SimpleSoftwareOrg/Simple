#include "lib/mod/explore/catalog/tests/explore_kit.h"

static const explore_kit_field target[] = {
    {"version", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"good_version", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"told", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"app_first", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"screens_first", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"app_digest", EV_U8, EV_PLAIN, 40, 32, false, 0, 0},
    {"screens_digest", EV_U8, EV_PLAIN, 72, 32, false, 0, 0},
    {"target", EV_U32, EV_PLAIN, 104, 1, true, 1, 4294967295},
    {"project", EV_U32, EV_PLAIN, 108, 1, true, 1, 4294967295},
    {"weight", EV_U32, EV_PLAIN, 112, 1, true, 0, 4294967295},
    {"name_bytes", EV_U16, EV_TAIL_PART, 116, 1, true, 1, 128},
    {"rank", EV_U8, EV_PLAIN, 118, 1, true, 1, 4},
    {"kind", EV_U8, EV_PLAIN, 119, 1, true, 1, 32},
    {"is_on", EV_U8, EV_PLAIN, 120, 1, true, 0, 1},
    {"live", EV_U8, EV_PLAIN, 121, 1, true, 0, 1},
    {"why", EV_U8, EV_PLAIN, 122, 1, true, 1, 16},
    {"aim", EV_U8, EV_PLAIN, 123, 1, true, 0, 0},
    {"spare", EV_U32, EV_PLAIN, 124, 1, true, 0, 0},
};

static const explore_kit_field tally[] = {
    {"version", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"steps", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"processor_ms", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"target", EV_U32, EV_PLAIN, 24, 1, true, 1, 4294967295},
    {"hour", EV_U32, EV_PLAIN, 28, 1, true, 1, 4294967295},
    {"pieces", EV_U32, EV_PLAIN, 32, 1, true, 0, 4294967295},
    {"rechecks", EV_U32, EV_PLAIN, 36, 1, true, 0, 4294967295},
    {"dropped", EV_U32, EV_PLAIN, 40, 1, true, 0, 4294967295},
    {"failed", EV_U32, EV_PLAIN, 44, 1, true, 0, 4294967295},
    {"fresh", EV_U32, EV_PLAIN, 48, 1, true, 0, 4294967295},
    {"finds", EV_U32, EV_PLAIN, 52, 1, true, 0, 4294967295},
    {"screens_seen", EV_U32, EV_PLAIN, 56, 1, false, 0, 0},
    {"screens_all", EV_U32, EV_PLAIN, 60, 1, false, 0, 0},
    {"node", EV_U16, EV_PLAIN, 64, 1, true, 1, 65535},
    {"list_full", EV_U8, EV_PLAIN, 66, 1, true, 0, 1},
    {"spare", EV_U8, EV_PLAIN, 67, 1, true, 0, 0},
    {"dull_pieces", EV_U32, EV_PLAIN, 68, 1, true, 0, 4294967295},
};

static const explore_kit_field judged_row[] = {
    {"rule_part", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"times", EV_U32, EV_PLAIN, 8, 1, false, 0, 0},
    {"rule_number", EV_U16, EV_PLAIN, 12, 1, true, 0, 999},
    {"rule_family", EV_U8, EV_PLAIN, 14, 1, true, 1, 16},
    {"state", EV_U8, EV_PLAIN, 15, 1, true, 1, 4},
};

static const explore_kit_field judged[] = {
    {"version", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"target", EV_U32, EV_PLAIN, 8, 1, true, 1, 4294967295},
    {"hour", EV_U32, EV_PLAIN, 12, 1, true, 1, 4294967295},
    {"count", EV_U16, EV_TAIL_COUNT, 16, 1, true, 1, 256},
    {"node", EV_U16, EV_PLAIN, 18, 1, true, 1, 65535},
    {"spare", EV_U32, EV_PLAIN, 20, 1, true, 0, 0},
};

static const explore_kit_field found[] = {
    {"version", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"seed", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"cause", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"rule_part", EV_U64, EV_PLAIN, 24, 1, false, 0, 0},
    {"spent_ms", EV_U64, EV_PLAIN, 32, 1, false, 0, 0},
    {"app_digest", EV_U8, EV_PLAIN, 40, 32, false, 0, 0},
    {"screens_digest", EV_U8, EV_PLAIN, 72, 32, false, 0, 0},
    {"old_digest", EV_U8, EV_PLAIN, 104, 32, false, 0, 0},
    {"list_digest", EV_U8, EV_PLAIN, 136, 32, false, 0, 0},
    {"list_bytes", EV_U32, EV_PLAIN, 168, 1, true, 1, 65536},
    {"steps", EV_U32, EV_PLAIN, 172, 1, true, 1, 4294967295},
    {"generator", EV_U32, EV_PLAIN, 176, 1, true, 0, 4294967295},
    {"target", EV_U32, EV_PLAIN, 180, 1, true, 1, 4294967295},
    {"node", EV_U16, EV_PLAIN, 184, 1, true, 1, 65535},
    {"rule_number", EV_U16, EV_PLAIN, 186, 1, true, 0, 999},
    {"rule_bytes", EV_U16, EV_TAIL_PART, 188, 1, true, 1, 64},
    {"rule_family", EV_U8, EV_PLAIN, 190, 1, true, 1, 16},
    {"way", EV_U8, EV_PLAIN, 191, 1, true, 1, 32},
};

static const explore_kit_field checked[] = {
    {"find", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"cause", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"processor_ms", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"list_digest", EV_U8, EV_PLAIN, 24, 32, false, 0, 0},
    {"list_bytes", EV_U32, EV_PLAIN, 56, 1, true, 0, 65536},
    {"steps", EV_U32, EV_PLAIN, 60, 1, true, 0, 4294967295},
    {"node", EV_U16, EV_PLAIN, 64, 1, true, 1, 65535},
    {"runs", EV_U8, EV_PLAIN, 66, 1, true, 0, 16},
    {"came_back", EV_U8, EV_PLAIN, 67, 1, true, 0, 16},
    {"end", EV_U8, EV_PLAIN, 68, 1, true, 1, 4},
    {"finished", EV_U8, EV_PLAIN, 69, 1, true, 0, 1},
    {"spare", EV_U8, EV_PLAIN, 70, 2, true, 0, 0},
};

static const explore_kit_field case_opened[] = {
    {"find", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"checked", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"cause", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"version", EV_U64, EV_PLAIN, 24, 1, true, 1, INT64_MAX},
    {"good_version", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"before", EV_U64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"found_us", EV_I64, EV_PLAIN, 48, 1, true, 1, INT64_MAX},
    {"rule_part", EV_U64, EV_PLAIN, 56, 1, false, 0, 0},
    {"list_digest", EV_U8, EV_PLAIN, 64, 32, false, 0, 0},
    {"list_bytes", EV_U32, EV_PLAIN, 96, 1, true, 1, 65536},
    {"steps_before", EV_U32, EV_PLAIN, 100, 1, true, 1, 4294967295},
    {"steps", EV_U32, EV_PLAIN, 104, 1, true, 1, 4294967295},
    {"target", EV_U32, EV_PLAIN, 108, 1, true, 1, 4294967295},
    {"project", EV_U32, EV_PLAIN, 112, 1, true, 1, 4294967295},
    {"place", EV_U32, EV_PLAIN, 116, 1, true, 1, 4294967295},
    {"limit", EV_U32, EV_PLAIN, 120, 1, true, 1, 4294967295},
    {"users", EV_U32, EV_PLAIN, 124, 1, true, 0, 0},
    {"rule_number", EV_U16, EV_PLAIN, 128, 1, true, 0, 999},
    {"name_bytes", EV_U16, EV_TAIL_PART, 130, 1, true, 1, 128},
    {"rule_bytes", EV_U16, EV_TAIL_PART, 132, 1, true, 1, 64},
    {"rule_family", EV_U8, EV_PLAIN, 134, 1, true, 1, 16},
    {"way", EV_U8, EV_PLAIN, 135, 1, true, 1, 32},
    {"about", EV_U8, EV_PLAIN, 136, 1, true, 1, 2},
    {"runs", EV_U8, EV_PLAIN, 137, 1, true, 1, 16},
    {"came_back", EV_U8, EV_PLAIN, 138, 1, true, 0, 16},
    {"finished", EV_U8, EV_PLAIN, 139, 1, true, 0, 1},
    {"spare", EV_U32, EV_PLAIN, 140, 1, true, 0, 0},
};

static const explore_kit_field case_seen[] = {
    {"case_number", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"version", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"cause", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"target", EV_U32, EV_PLAIN, 24, 1, true, 1, 4294967295},
    {"project", EV_U32, EV_PLAIN, 28, 1, true, 1, 4294967295},
    {"times", EV_U32, EV_PLAIN, 32, 1, true, 10, 4294967295},
    {"spare", EV_U32, EV_PLAIN, 36, 1, true, 0, 0},
};

static const explore_kit_field case_closed[] = {
    {"case_number", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"version", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"cause", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"app_first", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"screens_first", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"good_version", EV_U64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"item.seq", EV_U64, EV_PLAIN, 48, 1, true, 0, INT64_MAX},
    {"item.cluster", EV_U32, EV_PLAIN, 56, 1, true, 0, 4294967295},
    {"item.epoch", EV_U32, EV_PLAIN, 60, 1, true, 0, 4294967295},
    {"said", EV_U64, EV_PLAIN, 64, 1, true, 0, INT64_MAX},
    {"target", EV_U32, EV_PLAIN, 72, 1, true, 1, 4294967295},
    {"project", EV_U32, EV_PLAIN, 76, 1, true, 1, 4294967295},
    {"person", EV_U32, EV_PLAIN, 80, 1, true, 0, 4294967295},
    {"how", EV_U8, EV_PLAIN, 84, 1, true, 1, 16},
    {"quiet", EV_U8, EV_PLAIN, 85, 1, true, 0, 2},
    {"spare", EV_U16, EV_PLAIN, 86, 1, true, 0, 0},
};

static const explore_kit_field rule_changed[] = {
    {"rule_part", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"counted", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"said", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"find", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"target", EV_U32, EV_PLAIN, 32, 1, true, 0, 4294967295},
    {"person", EV_U32, EV_PLAIN, 36, 1, true, 0, 4294967295},
    {"rule_number", EV_U16, EV_PLAIN, 40, 1, true, 0, 999},
    {"rule_family", EV_U8, EV_PLAIN, 42, 1, true, 1, 16},
    {"state", EV_U8, EV_PLAIN, 43, 1, true, 1, 4},
    {"state_before", EV_U8, EV_PLAIN, 44, 1, true, 1, 4},
    {"why", EV_U8, EV_PLAIN, 45, 1, true, 1, 16},
    {"spare", EV_U8, EV_PLAIN, 46, 2, true, 0, 0},
};

static const explore_kit_field paused[] = {
    {"case_number", EV_U64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"said", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"target", EV_U32, EV_PLAIN, 16, 1, true, 0, 4294967295},
    {"person", EV_U32, EV_PLAIN, 20, 1, true, 0, 4294967295},
    {"cases", EV_U32, EV_PLAIN, 24, 1, true, 0, 4294967295},
    {"limit", EV_U32, EV_PLAIN, 28, 1, true, 1, 4294967295},
    {"is_on", EV_U8, EV_PLAIN, 32, 1, true, 0, 1},
    {"why", EV_U8, EV_PLAIN, 33, 1, true, 1, 16},
    {"spare", EV_U8, EV_PLAIN, 34, 6, true, 0, 0},
};

static const explore_kit_field limit_set[] = {
    {"answer_to", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"limit", EV_U32, EV_PLAIN, 8, 1, true, 1, 4294967295},
    {"person", EV_U32, EV_PLAIN, 12, 1, true, 1, 4294967295},
    {"caller", EV_U8, EV_PLAIN, 16, 1, true, 1, 1},
    {"spare", EV_U8, EV_PLAIN, 17, 7, true, 0, 0},
};

static const explore_kit_field version_told[] = {
    {"source", EV_U64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"good_version", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"app_digest", EV_U8, EV_PLAIN, 16, 32, false, 0, 0},
    {"screens_digest", EV_U8, EV_PLAIN, 48, 32, false, 0, 0},
    {"project", EV_U32, EV_PLAIN, 80, 1, true, 0, 4294967295},
    {"name_bytes", EV_U16, EV_TAIL_PART, 84, 1, true, 0, 128},
    {"kind", EV_U8, EV_PLAIN, 86, 1, true, 0, 32},
    {"what", EV_U8, EV_PLAIN, 87, 1, true, 1, 6},
    {"has_screen", EV_U8, EV_PLAIN, 88, 1, true, 0, 2},
    {"source_system", EV_U8, EV_PLAIN, 89, 1, true, 0, 16},
    {"spare", EV_U8, EV_PLAIN, 90, 6, true, 0, 0},
};

static const explore_kit_field found_again[] = {
    {"version", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"cause", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"target", EV_U32, EV_PLAIN, 16, 1, true, 1, 4294967295},
    {"hour", EV_U32, EV_PLAIN, 20, 1, true, 1, 4294967295},
    {"times", EV_U32, EV_PLAIN, 24, 1, true, 1, 4294967295},
    {"node", EV_U16, EV_PLAIN, 28, 1, true, 1, 65535},
    {"spare", EV_U16, EV_PLAIN, 30, 1, true, 0, 0},
};

static const explore_kit_field rule_named[] = {
    {"rule_part", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"version", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"target", EV_U32, EV_PLAIN, 16, 1, true, 0, 4294967295},
    {"rule_number", EV_U16, EV_PLAIN, 20, 1, true, 0, 999},
    {"rule_bytes", EV_U16, EV_TAIL_PART, 22, 1, true, 1, 64},
    {"sentence_bytes", EV_U16, EV_TAIL_PART, 24, 1, true, 0, 1024},
    {"rule_family", EV_U8, EV_PLAIN, 26, 1, true, 1, 16},
    {"ended", EV_U8, EV_PLAIN, 27, 1, true, 0, 1},
    {"cut", EV_U8, EV_PLAIN, 28, 1, true, 0, 1},
    {"spare", EV_U8, EV_PLAIN, 29, 3, true, 0, 0},
};

static const explore_kit_field rule_said[] = {
    {"rule_part", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"case_number", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"answer_to", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"reason_bytes", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"reason_digest", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
    {"target", EV_U32, EV_PLAIN, 64, 1, true, 0, 4294967295},
    {"person", EV_U32, EV_PLAIN, 68, 1, true, 1, 4294967295},
    {"rule_number", EV_U16, EV_PLAIN, 72, 1, true, 0, 999},
    {"rule_family", EV_U8, EV_PLAIN, 74, 1, true, 0, 16},
    {"say", EV_U8, EV_PLAIN, 75, 1, true, 1, 4},
    {"caller", EV_U8, EV_PLAIN, 76, 1, true, 1, 2},
    {"reason_seal", EV_U8, EV_PLAIN, 77, 1, false, 0, 0},
    {"spare", EV_U8, EV_PLAIN, 78, 2, true, 0, 0},
};

static const explore_kit_field switched[] = {
    {"answer_to", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"target", EV_U32, EV_PLAIN, 8, 1, true, 0, 4294967295},
    {"person", EV_U32, EV_PLAIN, 12, 1, true, 1, 4294967295},
    {"is_on", EV_U8, EV_PLAIN, 16, 1, true, 0, 1},
    {"caller", EV_U8, EV_PLAIN, 17, 1, true, 1, 2},
    {"spare", EV_U8, EV_PLAIN, 18, 6, true, 0, 0},
};

static const explore_kit_field refused[] = {
    {"about", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"cause", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"answer_to", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"target", EV_U32, EV_PLAIN, 24, 1, true, 0, 4294967295},
    {"person", EV_U32, EV_PLAIN, 28, 1, true, 0, 4294967295},
    {"what", EV_U8, EV_PLAIN, 32, 1, true, 0, 17},
    {"reason", EV_U8, EV_PLAIN, 33, 1, true, 1, 32},
    {"spare", EV_U8, EV_PLAIN, 34, 6, true, 0, 0},
};

static const explore_kit_field rested[] = {
    {"version", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"until_us", EV_I64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"target", EV_U32, EV_PLAIN, 16, 1, true, 1, 4294967295},
    {"code", EV_I32, EV_PLAIN, 20, 1, false, 0, 0},
    {"node", EV_U16, EV_PLAIN, 24, 1, true, 1, 65535},
    {"failed", EV_U16, EV_PLAIN, 26, 1, true, 1, 65535},
    {"why", EV_U8, EV_PLAIN, 28, 1, true, 1, 16},
    {"spare", EV_U8, EV_PLAIN, 29, 3, true, 0, 0},
};

const explore_kit_layout explore_kit_layouts[EXPLORE_KIT_ENTRIES] = {
    {"explore.target", target, 18, NULL, 0, EV_TAIL_TEXT, 128, 128, 0},
    {"explore.tally", tally, 17, NULL, 0, EV_TAIL_NONE, 72, 0, 0},
    {"explore.judged", judged, 6, judged_row, 5, EV_TAIL_RECORDS, 24, 4096, 16},
    {"explore.found", found, 18, NULL, 0, EV_TAIL_TEXT, 192, 64, 0},
    {"explore.checked", checked, 12, NULL, 0, EV_TAIL_NONE, 72, 0, 0},
    {"explore.case_opened", case_opened, 27, NULL, 0, EV_TAIL_TEXT, 144, 192, 0},
    {"explore.case_seen", case_seen, 7, NULL, 0, EV_TAIL_NONE, 40, 0, 0},
    {"explore.case_closed", case_closed, 16, NULL, 0, EV_TAIL_NONE, 88, 0, 0},
    {"explore.rule_changed", rule_changed, 12, NULL, 0, EV_TAIL_NONE, 48, 0, 0},
    {"explore.paused", paused, 9, NULL, 0, EV_TAIL_NONE, 40, 0, 0},
    {"explore.limit_set", limit_set, 5, NULL, 0, EV_TAIL_NONE, 24, 0, 0},
    {"explore.version_told", version_told, 11, NULL, 0, EV_TAIL_TEXT, 96, 128, 0},
    {"explore.found_again", found_again, 7, NULL, 0, EV_TAIL_NONE, 32, 0, 0},
    {"explore.rule_named", rule_named, 10, NULL, 0, EV_TAIL_TEXT, 32, 1088, 0},
    {"explore.rule_said", rule_said, 13, NULL, 0, EV_TAIL_NONE, 80, 0, 0},
    {"explore.switched", switched, 6, NULL, 0, EV_TAIL_NONE, 24, 0, 0},
    {"explore.refused", refused, 8, NULL, 0, EV_TAIL_NONE, 40, 0, 0},
    {"explore.rested", rested, 8, NULL, 0, EV_TAIL_NONE, 32, 0, 0},
};
