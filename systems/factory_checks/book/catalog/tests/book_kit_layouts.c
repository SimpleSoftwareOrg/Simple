#include "systems/factory_checks/book/catalog/tests/book_kit.h"

static const book_kit_field known[] = {
    {"check", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"version", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"yes", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"instead", EV_U64, EV_PLAIN, 24, 1, true, 0, 0},
    {"proof", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
    {"project", EV_U32, EV_PLAIN, 64, 1, true, 1, 4294967295},
    {"name_bytes", EV_U16, EV_TAIL_PART, 68, 1, true, 1, 160},
    {"group", EV_U8, EV_PLAIN, 70, 1, true, 0, 9},
    {"kind", EV_U8, EV_PLAIN, 71, 1, true, 0, 8},
    {"state", EV_U8, EV_PLAIN, 72, 1, true, 1, 3},
    {"yes_form", EV_U8, EV_PLAIN, 73, 1, true, 0, 1},
    {"later_2", EV_U16, EV_PLAIN, 74, 1, true, 0, 0},
    {"later_4", EV_U32, EV_PLAIN, 76, 1, true, 0, 0},
};

static const book_kit_field counted_row[] = {
    {"check", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"version", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"cpu_ms", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"wait_ms", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"runs", EV_U32, EV_PLAIN, 32, 1, true, 0, 4294967295},
    {"reds", EV_U32, EV_PLAIN, 36, 1, true, 0, 4294967295},
    {"catches", EV_U32, EV_PLAIN, 40, 1, true, 0, 4294967295},
    {"false_alarms", EV_U32, EV_PLAIN, 44, 1, true, 0, 4294967295},
    {"unsteady", EV_U32, EV_PLAIN, 48, 1, true, 0, 4294967295},
    {"given_up", EV_U32, EV_PLAIN, 52, 1, true, 0, 4294967295},
    {"left_out", EV_U32, EV_PLAIN, 56, 1, true, 0, 4294967295},
    {"not_run", EV_U32, EV_PLAIN, 60, 1, true, 0, 4294967295},
    {"wait_timed", EV_U32, EV_PLAIN, 64, 1, true, 0, 4294967295},
    {"cpu_timed", EV_U32, EV_PLAIN, 68, 1, true, 0, 4294967295},
    {"began", EV_U32, EV_PLAIN, 72, 1, true, 0, 4294967295},
    {"last", EV_U32, EV_PLAIN, 76, 1, true, 0, 4294967295},
    {"corner", EV_U16, EV_PLAIN, 80, 1, true, 1, 65535},
    {"later_2", EV_U16, EV_PLAIN, 82, 1, true, 0, 0},
    {"later_4", EV_U32, EV_PLAIN, 84, 1, true, 0, 0},
};

static const book_kit_field counted[] = {
    {"handed", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"project", EV_U32, EV_PLAIN, 8, 1, true, 1, 4294967295},
    {"series", EV_U32, EV_PLAIN, 12, 1, true, 1, 4294967295},
    {"first_day", EV_U32, EV_PLAIN, 16, 1, true, 1, 4294967295},
    {"last_day", EV_U32, EV_PLAIN, 20, 1, true, 1, 4294967295},
    {"rows", EV_U16, EV_TAIL_COUNT, 24, 1, true, 1, 700},
    {"part", EV_U16, EV_PLAIN, 26, 1, true, 1, 65535},
    {"parts", EV_U16, EV_PLAIN, 28, 1, true, 1, 65535},
    {"later_2", EV_U16, EV_PLAIN, 30, 1, true, 0, 0},
};

static const book_kit_field missed[] = {
    {"check", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"version", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"fault", EV_U64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"tree", EV_U8, EV_PLAIN, 24, 32, false, 0, 0},
    {"project", EV_U32, EV_PLAIN, 56, 1, true, 1, 4294967295},
    {"day", EV_U32, EV_PLAIN, 60, 1, true, 0, 4294967295},
    {"corner", EV_U16, EV_PLAIN, 64, 1, true, 0, 65535},
    {"how", EV_U8, EV_PLAIN, 66, 1, true, 1, 4},
    {"tree_form", EV_U8, EV_PLAIN, 67, 1, true, 1, 3},
    {"later_4", EV_U32, EV_PLAIN, 68, 1, true, 0, 0},
};

static const book_kit_field moved[] = {
    {"check", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"version", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"proof", EV_U8, EV_PLAIN, 16, 32, false, 0, 0},
    {"yes", EV_U64, EV_PLAIN, 48, 1, false, 0, 0},
    {"run", EV_U64, EV_PLAIN, 56, 1, true, 0, INT64_MAX},
    {"cpu_ms", EV_U64, EV_PLAIN, 64, 1, true, 0, INT64_MAX},
    {"wait_ms", EV_U64, EV_PLAIN, 72, 1, true, 0, INT64_MAX},
    {"wait_timed", EV_U32, EV_PLAIN, 80, 1, true, 0, 4294967295},
    {"cpu_timed", EV_U32, EV_PLAIN, 84, 1, true, 0, 4294967295},
    {"runs", EV_U32, EV_PLAIN, 88, 1, true, 0, 4294967295},
    {"reds", EV_U32, EV_PLAIN, 92, 1, true, 0, 4294967295},
    {"catches", EV_U32, EV_PLAIN, 96, 1, true, 0, 4294967295},
    {"false_alarms", EV_U32, EV_PLAIN, 100, 1, true, 0, 4294967295},
    {"unsteady", EV_U32, EV_PLAIN, 104, 1, true, 0, 4294967295},
    {"misses", EV_U32, EV_PLAIN, 108, 1, true, 0, 4294967295},
    {"began", EV_U32, EV_PLAIN, 112, 1, true, 0, 4294967295},
    {"most", EV_U32, EV_PLAIN, 116, 1, true, 0, 1000000},
    {"project", EV_U32, EV_PLAIN, 120, 1, true, 1, 4294967295},
    {"person", EV_U32, EV_PLAIN, 124, 1, true, 0, 4294967295},
    {"corner", EV_U16, EV_PLAIN, 128, 1, true, 0, 65535},
    {"share", EV_U16, EV_PLAIN, 130, 1, true, 0, 1000},
    {"rule", EV_U16, EV_PLAIN, 132, 1, true, 0, 65535},
    {"from", EV_U8, EV_PLAIN, 134, 1, true, 1, 4},
    {"to_state", EV_U8, EV_PLAIN, 135, 1, true, 1, 4},
    {"why", EV_U8, EV_PLAIN, 136, 1, true, 1, 11},
    {"by_whom", EV_U8, EV_PLAIN, 137, 1, true, 1, 3},
    {"yes_form", EV_U8, EV_PLAIN, 138, 1, true, 0, 1},
    {"later_1", EV_U8, EV_PLAIN, 139, 1, true, 0, 0},
    {"later_4", EV_U32, EV_PLAIN, 140, 1, true, 0, 0},
};

static const book_kit_field noisy[] = {
    {"check", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"version", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"project", EV_U32, EV_PLAIN, 16, 1, true, 1, 4294967295},
    {"runs", EV_U32, EV_PLAIN, 20, 1, true, 0, 4294967295},
    {"reds", EV_U32, EV_PLAIN, 24, 1, true, 0, 4294967295},
    {"ended", EV_U32, EV_PLAIN, 28, 1, true, 0, 4294967295},
    {"false_alarms", EV_U32, EV_PLAIN, 32, 1, true, 0, 4294967295},
    {"unsteady", EV_U32, EV_PLAIN, 36, 1, true, 0, 4294967295},
    {"corner", EV_U16, EV_PLAIN, 40, 1, true, 0, 65535},
    {"why", EV_U8, EV_PLAIN, 42, 1, true, 1, 3},
    {"later_1", EV_U8, EV_PLAIN, 43, 1, true, 0, 0},
    {"later_4", EV_U32, EV_PLAIN, 44, 1, true, 0, 0},
};

static const book_kit_field stage_set[] = {
    {"yes", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"project", EV_U32, EV_PLAIN, 8, 1, true, 1, 4294967295},
    {"day", EV_U32, EV_PLAIN, 12, 1, true, 1, 4294967295},
    {"stage", EV_U8, EV_PLAIN, 16, 1, true, 1, 4},
    {"yes_form", EV_U8, EV_PLAIN, 17, 1, true, 1, 1},
    {"later_2", EV_U16, EV_PLAIN, 18, 1, true, 0, 0},
    {"later_4", EV_U32, EV_PLAIN, 20, 1, true, 0, 0},
};

static const book_kit_field corner[] = {
    {"project", EV_U32, EV_PLAIN, 0, 1, true, 1, 4294967295},
    {"corner", EV_U16, EV_PLAIN, 4, 1, true, 1, 65535},
    {"path_bytes", EV_U16, EV_TAIL_PART, 6, 1, true, 1, 200},
    {"later_8", EV_U64, EV_PLAIN, 8, 1, true, 0, 0},
};

static const book_kit_field gone_row[] = {
    {"check", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"went_to", EV_U64, EV_PLAIN, 8, 1, true, 0, 0},
    {"why", EV_U8, EV_PLAIN, 16, 1, true, 0, 0},
    {"later", EV_U8, EV_PLAIN, 17, 7, true, 0, 0},
};

static const book_kit_field gone[] = {
    {"handed", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"yes", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"project", EV_U32, EV_PLAIN, 16, 1, true, 1, 4294967295},
    {"rows", EV_U16, EV_TAIL_COUNT, 20, 1, true, 1, 2048},
    {"yes_form", EV_U8, EV_PLAIN, 22, 1, true, 0, 1},
    {"later_1", EV_U8, EV_PLAIN, 23, 1, true, 0, 0},
};

static const book_kit_field handed[] = {
    {"list", EV_U8, EV_PLAIN, 0, 32, false, 0, 0},
    {"commit", EV_U8, EV_PLAIN, 32, 32, false, 0, 0},
    {"bytes", EV_U64, EV_PLAIN, 64, 1, true, 0, INT64_MAX},
    {"made_us", EV_U64, EV_PLAIN, 72, 1, true, 1, INT64_MAX},
    {"run", EV_U64, EV_PLAIN, 80, 1, true, 0, INT64_MAX},
    {"lines", EV_U32, EV_PLAIN, 88, 1, true, 0, 65535},
    {"project", EV_U32, EV_PLAIN, 92, 1, true, 1, 4294967295},
    {"person", EV_U32, EV_PLAIN, 96, 1, true, 0, 4294967295},
    {"series", EV_U32, EV_PLAIN, 100, 1, true, 0, 4294967295},
    {"first_day", EV_U32, EV_PLAIN, 104, 1, true, 0, 4294967295},
    {"last_day", EV_U32, EV_PLAIN, 108, 1, true, 0, 4294967295},
    {"what", EV_U8, EV_PLAIN, 112, 1, true, 1, 5},
    {"commit_form", EV_U8, EV_PLAIN, 113, 1, true, 0, 2},
    {"piece", EV_U16, EV_PLAIN, 114, 1, true, 0, 0},
    {"pieces", EV_U16, EV_PLAIN, 116, 1, true, 0, 0},
    {"later_2", EV_U16, EV_PLAIN, 118, 1, true, 0, 0},
};

static const book_kit_field part_taken[] = {
    {"list", EV_U8, EV_PLAIN, 0, 32, false, 0, 0},
    {"handed", EV_U64, EV_PLAIN, 32, 1, true, 1, INT64_MAX},
    {"first", EV_U32, EV_PLAIN, 40, 1, true, 1, 4294967295},
    {"lines", EV_U32, EV_PLAIN, 44, 1, true, 1, 700},
    {"part", EV_U16, EV_PLAIN, 48, 1, true, 1, 65535},
    {"parts", EV_U16, EV_PLAIN, 50, 1, true, 1, 65535},
    {"what", EV_U8, EV_PLAIN, 52, 1, true, 1, 5},
    {"later", EV_U8, EV_PLAIN, 53, 3, true, 0, 0},
};

static const book_kit_field list_answered[] = {
    {"list", EV_U8, EV_PLAIN, 0, 32, false, 0, 0},
    {"handed", EV_U64, EV_PLAIN, 32, 1, true, 1, INT64_MAX},
    {"lines", EV_U32, EV_PLAIN, 40, 1, true, 0, 65535},
    {"taken", EV_U32, EV_PLAIN, 44, 1, true, 0, 4294967295},
    {"left_out", EV_U32, EV_PLAIN, 48, 1, true, 0, 4294967295},
    {"bad_line", EV_U32, EV_PLAIN, 52, 1, true, 0, 65535},
    {"gone", EV_U32, EV_PLAIN, 56, 1, true, 0, 4294967295},
    {"what", EV_U8, EV_PLAIN, 60, 1, true, 1, 5},
    {"result", EV_U8, EV_PLAIN, 61, 1, true, 1, 3},
    {"reason", EV_U8, EV_PLAIN, 62, 1, true, 0, 13},
    {"later_1", EV_U8, EV_PLAIN, 63, 1, true, 0, 0},
};

static const book_kit_field looked_row[] = {
    {"check", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"corner", EV_U16, EV_PLAIN, 8, 1, true, 1, 65535},
    {"later_2", EV_U16, EV_PLAIN, 10, 1, true, 0, 0},
    {"later_4", EV_U32, EV_PLAIN, 12, 1, true, 0, 0},
};

static const book_kit_field looked[] = {
    {"list", EV_U64, EV_PLAIN, 0, 1, true, 1, INT64_MAX},
    {"day", EV_U32, EV_PLAIN, 8, 1, true, 1, 4294967295},
    {"next", EV_U32, EV_PLAIN, 12, 1, true, 0, 4294967295},
    {"looked", EV_U32, EV_PLAIN, 16, 1, true, 0, 4294967295},
    {"moved", EV_U16, EV_PLAIN, 20, 1, true, 0, 65535},
    {"noisy", EV_U16, EV_PLAIN, 22, 1, true, 0, 65535},
    {"held", EV_U16, EV_TAIL_COUNT, 24, 1, true, 0, 256},
    {"rule", EV_U16, EV_PLAIN, 26, 1, true, 1, 65535},
    {"later_4", EV_U32, EV_PLAIN, 28, 1, true, 0, 0},
};

const book_kit_layout book_kit_layouts[BOOK_KIT_ENTRIES] = {
    {"book.known", known, 13, NULL, 0, EV_TAIL_TEXT, 80, 160, 0},
    {"book.counted", counted, 9, counted_row, 19, EV_TAIL_RECORDS, 32, 61600, 88},
    {"book.missed", missed, 10, NULL, 0, EV_TAIL_NONE, 72, 0, 0},
    {"book.moved", moved, 29, NULL, 0, EV_TAIL_NONE, 144, 0, 0},
    {"book.noisy", noisy, 12, NULL, 0, EV_TAIL_NONE, 48, 0, 0},
    {"book.stage_set", stage_set, 7, NULL, 0, EV_TAIL_NONE, 24, 0, 0},
    {"book.corner", corner, 4, NULL, 0, EV_TAIL_TEXT, 16, 200, 0},
    {"book.gone", gone, 6, gone_row, 4, EV_TAIL_RECORDS, 24, 49152, 24},
    {"book.handed", handed, 16, NULL, 0, EV_TAIL_NONE, 120, 0, 0},
    {"book.part_taken", part_taken, 8, NULL, 0, EV_TAIL_NONE, 56, 0, 0},
    {"book.list_answered", list_answered, 11, NULL, 0, EV_TAIL_NONE, 64, 0, 0},
    {"book.looked", looked, 9, looked_row, 4, EV_TAIL_RECORDS, 32, 4096, 16},
};
