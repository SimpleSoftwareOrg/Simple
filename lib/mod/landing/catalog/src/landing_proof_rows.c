#include "lib/mod/landing/catalog/landing_catalog.h"

static const ev_field landing_check_named_fields[] = {
    {.name = "key", .scalar = EV_U64, .offset = offsetof(landing_check_named, key), .count = 1},
    {.name = "check", .scalar = EV_U32, .offset = offsetof(landing_check_named, check), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_check_named, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_check_named, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = LANDING_NAME_BYTES_MOST},
    {.name = "folder_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_check_named, folder_bytes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_FOLDER_BYTES_MOST},
    {.name = "later_1", .scalar = EV_U32, .offset = offsetof(landing_check_named, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_asked_fields[] = {
    {.name = "key", .scalar = EV_U8, .offset = offsetof(landing_asked, key), .count = LANDING_DIGEST_BYTES},
    {.name = "question", .scalar = EV_U8, .offset = offsetof(landing_asked, question), .count = LANDING_DIGEST_BYTES},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(landing_asked, tree), .count = LANDING_DIGEST_BYTES},
    {.name = "ahead", .scalar = EV_U8, .offset = offsetof(landing_asked, ahead), .count = LANDING_DIGEST_BYTES},
    {.name = "build", .scalar = EV_U32, .offset = offsetof(landing_asked, build), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "seat", .scalar = EV_U32, .offset = offsetof(landing_asked, seat), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_asked, change), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_asked, version), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_asked, landing), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "check", .scalar = EV_U32, .offset = offsetof(landing_asked, check), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "about", .scalar = EV_U32, .offset = offsetof(landing_asked, about), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "not_machines", .scalar = EV_U32, .offset = offsetof(landing_asked, not_machines), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "limit_ms", .scalar = EV_U32, .offset = offsetof(landing_asked, limit_ms), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_asked, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "question_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_asked, question_bytes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_QUESTION_BYTES_MOST},
    {.name = "form", .scalar = EV_U8, .offset = offsetof(landing_asked, form), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "use", .scalar = EV_U8, .offset = offsetof(landing_asked, use), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(landing_asked, why), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "depth", .scalar = EV_U8, .offset = offsetof(landing_asked, depth), .count = 1, .bounded = true, .low = 0, .high = LANDING_CHANGES_MOST},
    {.name = "place", .scalar = EV_U8, .offset = offsetof(landing_asked, place), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "alone", .scalar = EV_U8, .offset = offsetof(landing_asked, alone), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "fresh", .scalar = EV_U8, .offset = offsetof(landing_asked, fresh), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "try", .scalar = EV_U8, .offset = offsetof(landing_asked, try), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_asked, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "tree_kind", .scalar = EV_U8, .offset = offsetof(landing_asked, tree_kind), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U32, .offset = offsetof(landing_asked, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_answer_came_fields[] = {
    {.name = "key", .scalar = EV_U8, .offset = offsetof(landing_answer_came, key), .count = LANDING_DIGEST_BYTES},
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(landing_answer_came, answer), .count = LANDING_DIGEST_BYTES},
    {.name = "log", .scalar = EV_U8, .offset = offsetof(landing_answer_came, log), .count = LANDING_DIGEST_BYTES},
    {.name = "ahead_log", .scalar = EV_U8, .offset = offsetof(landing_answer_came, ahead_log), .count = LANDING_DIGEST_BYTES},
    {.name = "build", .scalar = EV_U32, .offset = offsetof(landing_answer_came, build), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "answer_bytes", .scalar = EV_U32, .offset = offsetof(landing_answer_came, answer_bytes), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "log_bytes", .scalar = EV_U32, .offset = offsetof(landing_answer_came, log_bytes), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "ahead_log_bytes", .scalar = EV_U32, .offset = offsetof(landing_answer_came, ahead_log_bytes), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(landing_answer_came, what), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_answer_came, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(landing_answer_came, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_answer_came, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_listed_fields[] = {
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(landing_listed, tree), .count = LANDING_DIGEST_BYTES},
    {.name = "targets", .scalar = EV_U8, .offset = offsetof(landing_listed, targets), .count = LANDING_DIGEST_BYTES},
    {.name = "ahead_targets", .scalar = EV_U8, .offset = offsetof(landing_listed, ahead_targets), .count = LANDING_DIGEST_BYTES},
    {.name = "rules", .scalar = EV_U8, .offset = offsetof(landing_listed, rules), .count = LANDING_DIGEST_BYTES},
    {.name = "image", .scalar = EV_U8, .offset = offsetof(landing_listed, image), .count = LANDING_DIGEST_BYTES},
    {.name = "program", .scalar = EV_U8, .offset = offsetof(landing_listed, program), .count = LANDING_DIGEST_BYTES},
    {.name = "judge", .scalar = EV_U8, .offset = offsetof(landing_listed, judge), .count = LANDING_DIGEST_BYTES},
    {.name = "build", .scalar = EV_U32, .offset = offsetof(landing_listed, build), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "count", .scalar = EV_U32, .offset = offsetof(landing_listed, count), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "checks", .scalar = EV_U32, .offset = offsetof(landing_listed, checks), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "checks_ahead", .scalar = EV_U32, .offset = offsetof(landing_listed, checks_ahead), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_listed, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "tree_kind", .scalar = EV_U8, .offset = offsetof(landing_listed, tree_kind), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U16, .offset = offsetof(landing_listed, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_listed, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_red_fields[] = {
    {.name = "key", .scalar = EV_U64, .offset = offsetof(landing_red, key), .count = 1},
    {.name = "check", .scalar = EV_U32, .offset = offsetof(landing_red, check), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "machine", .scalar = EV_U32, .offset = offsetof(landing_red, machine), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
};

static const ev_field landing_told_fields[] = {
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(landing_told, answer), .count = LANDING_DIGEST_BYTES},
    {.name = "log", .scalar = EV_U8, .offset = offsetof(landing_told, log), .count = LANDING_DIGEST_BYTES},
    {.name = "key", .scalar = EV_U64, .offset = offsetof(landing_told, key), .count = 1},
    {.name = "build", .scalar = EV_U32, .offset = offsetof(landing_told, build), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "required", .scalar = EV_U32, .offset = offsetof(landing_told, required), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "seen", .scalar = EV_U32, .offset = offsetof(landing_told, seen), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "reds", .scalar = EV_U32, .offset = offsetof(landing_told, reds), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "machine", .scalar = EV_U32, .offset = offsetof(landing_told, machine), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "took_ms", .scalar = EV_U32, .offset = offsetof(landing_told, took_ms), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "answer_bytes", .scalar = EV_U32, .offset = offsetof(landing_told, answer_bytes), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "log_bytes", .scalar = EV_U32, .offset = offsetof(landing_told, log_bytes), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_told, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "named", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(landing_told, named), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_REDS_MOST},
    {.name = "verdict", .scalar = EV_U8, .offset = offsetof(landing_told, verdict), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "level", .scalar = EV_U8, .offset = offsetof(landing_told, level), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(landing_told, reason), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "differs", .scalar = EV_U8, .offset = offsetof(landing_told, differs), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "machines", .scalar = EV_U8, .offset = offsetof(landing_told, machines), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "late", .scalar = EV_U8, .offset = offsetof(landing_told, late), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_told, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_told, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_dropped_fields[] = {
    {.name = "build", .scalar = EV_U32, .offset = offsetof(landing_dropped, build), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_dropped, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(landing_dropped, why), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_dropped, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(landing_dropped, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_dropped, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_cleared_fields[] = {
    {.name = "build", .scalar = EV_U32, .offset = offsetof(landing_cleared, build), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "check", .scalar = EV_U32, .offset = offsetof(landing_cleared, check), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "green_build", .scalar = EV_U32, .offset = offsetof(landing_cleared, green_build), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_cleared, landing), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_cleared, change), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_cleared, version), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(landing_cleared, why), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_cleared, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(landing_cleared, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_cleared, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_withdrawn_fields[] = {
    {.name = "question", .scalar = EV_U8, .offset = offsetof(landing_withdrawn, question), .count = LANDING_DIGEST_BYTES},
    {.name = "build", .scalar = EV_U32, .offset = offsetof(landing_withdrawn, build), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_withdrawn, landing), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "line", .scalar = EV_U8, .offset = offsetof(landing_withdrawn, line), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(landing_withdrawn, why), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "later_1", .scalar = EV_U16, .offset = offsetof(landing_withdrawn, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_withdrawn, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_machine_doubted_fields[] = {
    {.name = "machine", .scalar = EV_U32, .offset = offsetof(landing_machine_doubted, machine), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "check", .scalar = EV_U32, .offset = offsetof(landing_machine_doubted, check), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "build", .scalar = EV_U32, .offset = offsetof(landing_machine_doubted, build), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_machine_doubted, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "times", .scalar = EV_U32, .offset = offsetof(landing_machine_doubted, times), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(landing_machine_doubted, state), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_machine_doubted, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(landing_machine_doubted, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_machine_doubted, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_4", .scalar = EV_U32, .offset = offsetof(landing_machine_doubted, later_4), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry landing_check_named_entry = {
    .name = "landing.check_named", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_check_named),
    .fields = landing_check_named_fields, .field_count = sizeof landing_check_named_fields / sizeof landing_check_named_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = LANDING_NAME_BYTES_MOST + LANDING_FOLDER_BYTES_MOST};

const ev_entry landing_asked_entry = {.name = "landing.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_asked),
    .fields = landing_asked_fields, .field_count = sizeof landing_asked_fields / sizeof landing_asked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = LANDING_QUESTION_BYTES_MOST};

const ev_entry landing_answer_came_entry = {
    .name = "landing.answer_came", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_answer_came),
    .fields = landing_answer_came_fields, .field_count = sizeof landing_answer_came_fields / sizeof landing_answer_came_fields[0]};

const ev_entry landing_listed_entry = {.name = "landing.listed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_listed),
    .fields = landing_listed_fields, .field_count = sizeof landing_listed_fields / sizeof landing_listed_fields[0]};

const ev_entry landing_told_entry = {.name = "landing.told", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_told),
    .fields = landing_told_fields, .field_count = sizeof landing_told_fields / sizeof landing_told_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = LANDING_REDS_MOST * sizeof(landing_red), .tail_record_bytes = sizeof(landing_red),
    .tail_fields = landing_red_fields, .tail_field_count = sizeof landing_red_fields / sizeof landing_red_fields[0]};

const ev_entry landing_dropped_entry = {.name = "landing.dropped", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_dropped),
    .fields = landing_dropped_fields, .field_count = sizeof landing_dropped_fields / sizeof landing_dropped_fields[0]};

const ev_entry landing_cleared_entry = {.name = "landing.cleared", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_cleared),
    .fields = landing_cleared_fields, .field_count = sizeof landing_cleared_fields / sizeof landing_cleared_fields[0]};

const ev_entry landing_withdrawn_entry = {.name = "landing.withdrawn", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_withdrawn),
    .fields = landing_withdrawn_fields, .field_count = sizeof landing_withdrawn_fields / sizeof landing_withdrawn_fields[0]};

const ev_entry landing_machine_doubted_entry = {
    .name = "landing.machine_doubted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_machine_doubted),
    .fields = landing_machine_doubted_fields, .field_count = sizeof landing_machine_doubted_fields / sizeof landing_machine_doubted_fields[0]};
