#include "lib/mod/buildwork/catalog/tests/buildwork_kit.h"

static const buildwork_kit_field asked[] = {
    {"key", EV_U8, EV_PLAIN, 0, 32, false, 0, 0},
    {"tree", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
    {"question", EV_U8, EV_PLAIN, 64, 32, false, 0, 0},
    {"required", EV_U8, EV_PLAIN, 96, 32, false, 0, 0},
    {"asker", EV_U8, EV_PLAIN, 128, 32, false, 0, 0},
    {"workspace", EV_U64, EV_PLAIN, 160, 1, true, 0, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 168, 1, true, 0, INT64_MAX},
    {"version", EV_U64, EV_PLAIN, 176, 1, true, 1, INT64_MAX},
    {"against", EV_U64, EV_PLAIN, 184, 1, true, 0, INT64_MAX},
    {"serves", EV_U64, EV_PLAIN, 192, 1, true, 0, INT64_MAX},
    {"first_try", EV_U64, EV_PLAIN, 200, 1, true, 0, INT64_MAX},
    {"answer_to", EV_U64, EV_PLAIN, 208, 1, false, 0, 0},
    {"work", EV_U64, EV_PLAIN, 216, 1, false, 0, 0},
    {"project", EV_U32, EV_PLAIN, 224, 1, true, 1, 4294967295},
    {"person", EV_U32, EV_PLAIN, 228, 1, true, 0, 4294967295},
    {"day", EV_U32, EV_PLAIN, 232, 1, true, 0, 4294967295},
    {"question_bytes", EV_U16, EV_TAIL_PART, 236, 1, true, 0, 8192},
    {"kind", EV_U8, EV_PLAIN, 238, 1, true, 1, 4},
    {"use", EV_U8, EV_PLAIN, 239, 1, true, 1, 2},
    {"modes", EV_U8, EV_PLAIN, 240, 1, true, 1, 7},
    {"part", EV_U8, EV_PLAIN, 241, 1, true, 1, 3},
    {"parts", EV_U8, EV_PLAIN, 242, 1, true, 1, 3},
    {"why", EV_U8, EV_PLAIN, 243, 1, true, 1, 10},
    {"try", EV_U8, EV_PLAIN, 244, 1, true, 1, 16},
    {"fresh", EV_U8, EV_PLAIN, 245, 1, true, 0, 1},
    {"helps", EV_U8, EV_PLAIN, 246, 1, true, 0, 2},
    {"changed", EV_U8, EV_PLAIN, 247, 1, true, 0, 63},
    {"targets", EV_U32, EV_PLAIN, 248, 1, true, 0, 4294967295},
    {"not_machines", EV_U32, EV_PLAIN, 252, 1, true, 0, 4294967295},
};

static const buildwork_kit_field joined[] = {
    {"asked", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"with", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"waiting", EV_U8, EV_PLAIN, 16, 1, true, 2, 16},
    {"spare", EV_U8, EV_PLAIN, 17, 7, true, 0, 0},
};

static const buildwork_kit_field fit_wanted[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"version", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"spare", EV_U64, EV_PLAIN, 24, 1, true, 0, 0},
};

static const buildwork_kit_field answered_row[] = {
    {"check", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"status", EV_U8, EV_PLAIN, 8, 1, true, 0, 255},
    {"modes", EV_U8, EV_PLAIN, 9, 1, true, 0, 255},
    {"machine", EV_U8, EV_PLAIN, 10, 1, true, 0, 255},
    {"spare", EV_U8, EV_PLAIN, 11, 5, true, 0, 0},
};

static const buildwork_kit_field answered[] = {
    {"key", EV_U8, EV_PLAIN, 0, 32, false, 0, 0},
    {"answer", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
    {"details", EV_U8, EV_PLAIN, 64, 32, false, 0, 0},
    {"engine", EV_U8, EV_PLAIN, 96, 32, false, 0, 0},
    {"image", EV_U8, EV_PLAIN, 128, 32, false, 0, 0},
    {"asked", EV_U64, EV_PLAIN, 160, 1, true, 1, INT64_MAX},
    {"repeats", EV_U64, EV_PLAIN, 168, 1, true, 0, INT64_MAX},
    {"work", EV_U64, EV_PLAIN, 176, 1, false, 0, 0},
    {"peak_bytes", EV_U64, EV_PLAIN, 184, 1, true, 0, INT64_MAX},
    {"required", EV_U32, EV_PLAIN, 192, 1, true, 0, 4294967295},
    {"covered", EV_U32, EV_PLAIN, 196, 1, true, 0, 4294967295},
    {"red", EV_U32, EV_PLAIN, 200, 1, true, 0, 4294967295},
    {"ran", EV_U32, EV_PLAIN, 204, 1, true, 0, 4294967295},
    {"stored", EV_U32, EV_PLAIN, 208, 1, true, 0, 4294967295},
    {"touched", EV_U32, EV_PLAIN, 212, 1, true, 0, 4294967295},
    {"waited_ms", EV_U32, EV_PLAIN, 216, 1, true, 0, 4294967295},
    {"first_red_ms", EV_U32, EV_PLAIN, 220, 1, true, 0, 4294967295},
    {"ended_ms", EV_U32, EV_PLAIN, 224, 1, true, 0, 4294967295},
    {"project", EV_U32, EV_PLAIN, 228, 1, true, 1, 4294967295},
    {"reds", EV_U16, EV_TAIL_COUNT, 232, 1, true, 0, 256},
    {"checks", EV_U8, EV_PLAIN, 234, 1, true, 0, 255},
    {"verdict", EV_U8, EV_PLAIN, 235, 1, true, 1, 255},
    {"reason", EV_U8, EV_PLAIN, 236, 1, true, 0, 255},
    {"level", EV_U8, EV_PLAIN, 237, 1, true, 0, 255},
    {"engine_class", EV_U8, EV_PLAIN, 238, 1, true, 0, 255},
    {"made", EV_U8, EV_PLAIN, 239, 1, true, 1, 255},
    {"fault", EV_U8, EV_PLAIN, 240, 1, true, 0, 255},
    {"kind", EV_U8, EV_PLAIN, 241, 1, true, 1, 255},
    {"use", EV_U8, EV_PLAIN, 242, 1, true, 1, 255},
    {"fresh", EV_U8, EV_PLAIN, 243, 1, true, 0, 1},
    {"tries", EV_U8, EV_PLAIN, 244, 1, true, 0, 255},
    {"machine", EV_U8, EV_PLAIN, 245, 1, true, 0, 255},
    {"why", EV_U8, EV_PLAIN, 246, 1, true, 1, 255},
    {"spare", EV_U8, EV_PLAIN, 247, 1, true, 0, 0},
};

static const buildwork_kit_field cancelled[] = {
    {"asked", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"why", EV_U8, EV_PLAIN, 16, 1, true, 1, 7},
    {"spare", EV_U8, EV_PLAIN, 17, 7, true, 0, 0},
};

static const buildwork_kit_field told[] = {
    {"workspace", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"call", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"about", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"what", EV_U8, EV_PLAIN, 32, 1, true, 1, 4},
    {"said", EV_U8, EV_PLAIN, 33, 1, true, 1, 9},
    {"spare", EV_U8, EV_PLAIN, 34, 6, true, 0, 0},
};

static const buildwork_kit_field withdrawn[] = {
    {"first", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"last", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"witness", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"night", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"engine", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
    {"image", EV_U8, EV_PLAIN, 64, 32, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, 96, 1, true, 0, 4294967295},
    {"project", EV_U32, EV_PLAIN, 100, 1, true, 0, 4294967295},
    {"why", EV_U8, EV_PLAIN, 104, 1, true, 1, 2},
    {"running", EV_U8, EV_PLAIN, 105, 1, true, 0, 1},
    {"spare", EV_U8, EV_PLAIN, 106, 6, true, 0, 0},
};

static const buildwork_kit_field proof_asked_row[] = {
    {"tree", EV_U8, EV_PLAIN, 0, 32, false, 0, 0},
    {"path", EV_U64, EV_PLAIN, 32, 1, false, 0, 0},
    {"test", EV_U64, EV_PLAIN, 40, 1, false, 0, 0},
    {"fits", EV_U8, EV_PLAIN, 48, 1, true, 1, 6},
    {"spare", EV_U8, EV_PLAIN, 49, 7, true, 0, 0},
};

static const buildwork_kit_field proof_asked[] = {
    {"list", EV_U8, EV_PLAIN, 0, 32, false, 0, 0},
    {"tree", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
    {"workspace", EV_U64, EV_PLAIN, 64, 1, true, 1, INT64_MAX},
    {"edit", EV_U64, EV_PLAIN, 72, 1, true, 0, INT64_MAX},
    {"version", EV_U64, EV_PLAIN, 80, 1, true, 1, INT64_MAX},
    {"call", EV_U64, EV_PLAIN, 88, 1, true, 0, INT64_MAX},
    {"project", EV_U32, EV_PLAIN, 96, 1, true, 1, 4294967295},
    {"rows", EV_U16, EV_TAIL_COUNT, 100, 1, true, 1, 32},
    {"spare", EV_U8, EV_PLAIN, 102, 2, true, 0, 0},
};

static const buildwork_kit_field proof_answered[] = {
    {"proof", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"answer", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"before", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"test", EV_U64, EV_PLAIN, 24, 1, false, 0, 0},
    {"row", EV_U8, EV_PLAIN, 32, 1, true, 1, 32},
    {"outcome", EV_U8, EV_PLAIN, 33, 1, true, 1, 11},
    {"spare", EV_U8, EV_PLAIN, 34, 6, true, 0, 0},
};

static const buildwork_kit_field night_judged[] = {
    {"asked", EV_U64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
    {"answer", EV_U64, EV_PLAIN, 8, 1, true, 0, INT64_MAX},
    {"compared", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"version", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"since", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"details", EV_U8, EV_PLAIN, 40, 32, false, 0, 0},
    {"day", EV_U32, EV_PLAIN, 72, 1, true, 1, 4294967295},
    {"project", EV_U32, EV_PLAIN, 76, 1, true, 1, 4294967295},
    {"differs", EV_U32, EV_PLAIN, 80, 1, true, 0, 4294967295},
    {"result", EV_U8, EV_PLAIN, 84, 1, true, 1, 5},
    {"missed", EV_U8, EV_PLAIN, 85, 1, true, 0, 255},
    {"repeats", EV_U8, EV_PLAIN, 86, 1, true, 0, 3},
    {"spare_byte", EV_U8, EV_PLAIN, 87, 1, true, 0, 0},
    {"spare", EV_U64, EV_PLAIN, 88, 1, true, 0, 0},
};

static const buildwork_kit_field returned[] = {
    {"answer", EV_U8, EV_PLAIN, 0, 32, false, 0, 0},
    {"details", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
    {"asked", EV_U64, EV_PLAIN, 64, 1, true, 1, INT64_MAX},
    {"own", EV_U64, EV_PLAIN, 72, 1, true, 1, INT64_MAX},
    {"spare", EV_U64, EV_PLAIN, 80, 1, true, 0, 0},
};

static const buildwork_kit_field list_taken[] = {
    {"list", EV_U8, EV_PLAIN, 0, 32, false, 0, 0},
    {"asked", EV_U64, EV_PLAIN, 32, 1, true, 1, INT64_MAX},
    {"answered", EV_U64, EV_PLAIN, 40, 1, true, 1, INT64_MAX},
    {"what", EV_U8, EV_PLAIN, 48, 1, true, 1, 2},
    {"round", EV_U8, EV_PLAIN, 49, 1, true, 0, 3},
    {"spare", EV_U8, EV_PLAIN, 50, 6, true, 0, 0},
};

const buildwork_kit_layout buildwork_kit_layouts[BUILDWORK_KIT_ENTRIES] = {
    {"buildwork.asked", asked, 29, NULL, 0, EV_TAIL_TEXT, 256, 8192, 0},
    {"buildwork.joined", joined, 4, NULL, 0, EV_TAIL_NONE, 24, 0, 0},
    {"buildwork.fit_wanted", fit_wanted, 4, NULL, 0, EV_TAIL_NONE, 32, 0, 0},
    {"buildwork.answered", answered, 34, answered_row, 5, EV_TAIL_RECORDS, 248, 4096, 16},
    {"buildwork.cancelled", cancelled, 4, NULL, 0, EV_TAIL_NONE, 24, 0, 0},
    {"buildwork.told", told, 7, NULL, 0, EV_TAIL_NONE, 40, 0, 0},
    {"buildwork.withdrawn", withdrawn, 11, NULL, 0, EV_TAIL_NONE, 112, 0, 0},
    {"buildwork.proof_asked", proof_asked, 9, proof_asked_row, 5, EV_TAIL_RECORDS, 104, 3584, 56},
    {"buildwork.proof_answered", proof_answered, 7, NULL, 0, EV_TAIL_NONE, 40, 0, 0},
    {"buildwork.night_judged", night_judged, 14, NULL, 0, EV_TAIL_NONE, 96, 0, 0},
    {"buildwork.returned", returned, 5, NULL, 0, EV_TAIL_NONE, 88, 0, 0},
    {"buildwork.list_taken", list_taken, 6, NULL, 0, EV_TAIL_NONE, 56, 0, 0},
};
