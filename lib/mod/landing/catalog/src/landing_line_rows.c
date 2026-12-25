#include "lib/mod/landing/catalog/landing_catalog.h"

static const ev_field landing_opened_row_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(landing_opened_row, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(landing_opened_row, item.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(landing_opened_row, item.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(landing_opened_row, commit), .count = LANDING_DIGEST_BYTES},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_opened_row, change), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_opened_row, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "takes_back", .scalar = EV_U32, .offset = offsetof(landing_opened_row, takes_back), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "later_1", .scalar = EV_U32, .offset = offsetof(landing_opened_row, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_opened_fields[] = {
    {.name = "from_commit", .scalar = EV_U8, .offset = offsetof(landing_opened, from_commit), .count = LANDING_DIGEST_BYTES},
    {.name = "to_commit", .scalar = EV_U8, .offset = offsetof(landing_opened, to_commit), .count = LANDING_DIGEST_BYTES},
    {.name = "from_tree", .scalar = EV_U8, .offset = offsetof(landing_opened, from_tree), .count = LANDING_DIGEST_BYTES},
    {.name = "to_tree", .scalar = EV_U8, .offset = offsetof(landing_opened, to_tree), .count = LANDING_DIGEST_BYTES},
    {.name = "question", .scalar = EV_U8, .offset = offsetof(landing_opened, question), .count = LANDING_DIGEST_BYTES},
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(landing_opened, answer), .count = LANDING_DIGEST_BYTES},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_opened, landing), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "before", .scalar = EV_U32, .offset = offsetof(landing_opened, before), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "build", .scalar = EV_U32, .offset = offsetof(landing_opened, build), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "attempt", .scalar = EV_U32, .offset = offsetof(landing_opened, attempt), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_opened, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "changes", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(landing_opened, changes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_CHANGES_MOST},
    {.name = "line", .scalar = EV_U8, .offset = offsetof(landing_opened, line), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_opened, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "tree_kind", .scalar = EV_U8, .offset = offsetof(landing_opened, tree_kind), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U32, .offset = offsetof(landing_opened, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_opened, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_said_fields[] = {
    {.name = "order", .scalar = EV_U64, .offset = offsetof(landing_said, order), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(landing_said, commit), .count = LANDING_DIGEST_BYTES},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(landing_said, tree), .count = LANDING_DIGEST_BYTES},
    {.name = "output", .scalar = EV_U8, .offset = offsetof(landing_said, output), .count = LANDING_DIGEST_BYTES},
    {.name = "output_bytes", .scalar = EV_U32, .offset = offsetof(landing_said, output_bytes), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_said, change), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "try", .scalar = EV_U32, .offset = offsetof(landing_said, try), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "attempt", .scalar = EV_U32, .offset = offsetof(landing_said, attempt), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "program", .scalar = EV_U8, .offset = offsetof(landing_said, program), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(landing_said, result), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "refusal", .scalar = EV_U8, .offset = offsetof(landing_said, refusal), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "exit_code", .scalar = EV_U8, .offset = offsetof(landing_said, exit_code), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_said, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_said, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(landing_said, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "newest_landing", .scalar = EV_U32, .offset = offsetof(landing_said, newest_landing), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_said, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
};

static const ev_field landing_landed_fields[] = {
    {.name = "opened", .scalar = EV_U64, .offset = offsetof(landing_landed, opened), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(landing_landed, commit), .count = LANDING_DIGEST_BYTES},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(landing_landed, tree), .count = LANDING_DIGEST_BYTES},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_landed, landing), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "attempt", .scalar = EV_U32, .offset = offsetof(landing_landed, attempt), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_landed, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "changes", .scalar = EV_U8, .offset = offsetof(landing_landed, changes), .count = 1, .bounded = true, .low = 1, .high = LANDING_CHANGES_MOST},
    {.name = "taken_back", .scalar = EV_U8, .offset = offsetof(landing_landed, taken_back), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_CHANGES_MOST},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_landed, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "tree_kind", .scalar = EV_U8, .offset = offsetof(landing_landed, tree_kind), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U32, .offset = offsetof(landing_landed, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_landed, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_moved_outside_fields[] = {
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(landing_moved_outside, commit), .count = LANDING_DIGEST_BYTES},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(landing_moved_outside, tree), .count = LANDING_DIGEST_BYTES},
    {.name = "before", .scalar = EV_U32, .offset = offsetof(landing_moved_outside, before), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_moved_outside, landing), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_moved_outside, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "line", .scalar = EV_U8, .offset = offsetof(landing_moved_outside, line), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_moved_outside, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "tree_kind", .scalar = EV_U8, .offset = offsetof(landing_moved_outside, tree_kind), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_moved_outside, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_moved_outside, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_moved_outside, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_marked_fields[] = {
    {.name = "check", .scalar = EV_U32, .offset = offsetof(landing_marked, check), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_marked, landing), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "build", .scalar = EV_U32, .offset = offsetof(landing_marked, build), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_marked, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "line", .scalar = EV_U8, .offset = offsetof(landing_marked, line), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(landing_marked, state), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "fault", .scalar = EV_U8, .offset = offsetof(landing_marked, fault), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_marked, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_marked, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_owed_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(landing_owed, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(landing_owed, item.cluster), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(landing_owed, item.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "check", .scalar = EV_U32, .offset = offsetof(landing_owed, check), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_owed, landing), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_owed, change), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_owed, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "red_landing", .scalar = EV_U32, .offset = offsetof(landing_owed, red_landing), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_owed, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "folder_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_owed, folder_bytes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_FOLDER_BYTES_MOST},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(landing_owed, state), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_owed, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_owed, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_good_fields[] = {
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(landing_good, commit), .count = LANDING_DIGEST_BYTES},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(landing_good, tree), .count = LANDING_DIGEST_BYTES},
    {.name = "question", .scalar = EV_U8, .offset = offsetof(landing_good, question), .count = LANDING_DIGEST_BYTES},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_good, landing), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "before", .scalar = EV_U32, .offset = offsetof(landing_good, before), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "build", .scalar = EV_U32, .offset = offsetof(landing_good, build), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_good, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(landing_good, state), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_good, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "tree_kind", .scalar = EV_U8, .offset = offsetof(landing_good, tree_kind), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_good, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_good, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_good, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_4", .scalar = EV_U32, .offset = offsetof(landing_good, later_4), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_door_fields[] = {
    {.name = "wish", .scalar = EV_U64, .offset = offsetof(landing_door, wish), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "question", .scalar = EV_U8, .offset = offsetof(landing_door, question), .count = LANDING_DIGEST_BYTES},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_door, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(landing_door, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(landing_door, reason), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(landing_door, state), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "way", .scalar = EV_U8, .offset = offsetof(landing_door, way), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_door, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_door, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_copy_wanted_fields[] = {
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(landing_copy_wanted, commit), .count = LANDING_DIGEST_BYTES},
    {.name = "from_commit", .scalar = EV_U8, .offset = offsetof(landing_copy_wanted, from_commit), .count = LANDING_DIGEST_BYTES},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_copy_wanted, landing), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "try", .scalar = EV_U32, .offset = offsetof(landing_copy_wanted, try), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "place_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_copy_wanted, place_bytes), .count = 1,
     .bounded = true, .low = 1, .high = LANDING_PLACE_BYTES_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_copy_wanted, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = LANDING_BRANCH_BYTES_MOST},
    {.name = "sort", .scalar = EV_U8, .offset = offsetof(landing_copy_wanted, sort), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "line", .scalar = EV_U8, .offset = offsetof(landing_copy_wanted, line), .count = 1, .bounded = true, .low = 0, .high = LANDING_ROOM_FEW},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_copy_wanted, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_copy_wanted, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_copy_wanted, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_copy_wanted, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_copied_fields[] = {
    {.name = "wanted", .scalar = EV_U64, .offset = offsetof(landing_copied, wanted), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "again_us", .scalar = EV_I64, .offset = offsetof(landing_copied, again_us), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(landing_copied, commit), .count = LANDING_DIGEST_BYTES},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_copied, landing), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "try", .scalar = EV_U32, .offset = offsetof(landing_copied, try), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "place_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_copied, place_bytes), .count = 1,
     .bounded = true, .low = 1, .high = LANDING_PLACE_BYTES_MOST},
    {.name = "sort", .scalar = EV_U8, .offset = offsetof(landing_copied, sort), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "line", .scalar = EV_U8, .offset = offsetof(landing_copied, line), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(landing_copied, result), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_SOME},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_copied, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "later_1", .scalar = EV_U16, .offset = offsetof(landing_copied, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_task_wanted_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(landing_task_wanted, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(landing_task_wanted, item.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(landing_task_wanted, item.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "proof", .scalar = EV_U8, .offset = offsetof(landing_task_wanted, proof), .count = LANDING_DIGEST_BYTES},
    {.name = "check", .scalar = EV_U32, .offset = offsetof(landing_task_wanted, check), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_task_wanted, landing), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_task_wanted, change), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_task_wanted, version), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "proof_bytes", .scalar = EV_U32, .offset = offsetof(landing_task_wanted, proof_bytes), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "reasons", .scalar = EV_U32, .offset = offsetof(landing_task_wanted, reasons), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_task_wanted, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_task_wanted, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_NAME_BYTES_MOST},
    {.name = "folder_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_task_wanted, folder_bytes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_FOLDER_BYTES_MOST},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(landing_task_wanted, why), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_task_wanted, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(landing_task_wanted, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_task_wanted, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry landing_opened_entry = {.name = "landing.opened", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_opened),
    .fields = landing_opened_fields, .field_count = sizeof landing_opened_fields / sizeof landing_opened_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = LANDING_CHANGES_MOST * sizeof(landing_opened_row), .tail_record_bytes = sizeof(landing_opened_row),
    .tail_fields = landing_opened_row_fields, .tail_field_count = sizeof landing_opened_row_fields / sizeof landing_opened_row_fields[0]};

const ev_entry landing_said_entry = {.name = "landing.said", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_said),
    .fields = landing_said_fields, .field_count = sizeof landing_said_fields / sizeof landing_said_fields[0]};

const ev_entry landing_landed_entry = {.name = "landing.landed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_landed),
    .fields = landing_landed_fields, .field_count = sizeof landing_landed_fields / sizeof landing_landed_fields[0]};

const ev_entry landing_moved_outside_entry = {
    .name = "landing.moved_outside", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_moved_outside),
    .fields = landing_moved_outside_fields, .field_count = sizeof landing_moved_outside_fields / sizeof landing_moved_outside_fields[0]};

const ev_entry landing_marked_entry = {.name = "landing.marked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_marked),
    .fields = landing_marked_fields, .field_count = sizeof landing_marked_fields / sizeof landing_marked_fields[0]};

const ev_entry landing_owed_entry = {.name = "landing.owed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_owed),
    .fields = landing_owed_fields, .field_count = sizeof landing_owed_fields / sizeof landing_owed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = LANDING_FOLDER_BYTES_MOST};

const ev_entry landing_good_entry = {.name = "landing.good", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_good),
    .fields = landing_good_fields, .field_count = sizeof landing_good_fields / sizeof landing_good_fields[0]};

const ev_entry landing_door_entry = {.name = "landing.door", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_door),
    .fields = landing_door_fields, .field_count = sizeof landing_door_fields / sizeof landing_door_fields[0]};

const ev_entry landing_copy_wanted_entry = {
    .name = "landing.copy_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_copy_wanted),
    .fields = landing_copy_wanted_fields, .field_count = sizeof landing_copy_wanted_fields / sizeof landing_copy_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = LANDING_PLACE_BYTES_MOST + LANDING_BRANCH_BYTES_MOST};

const ev_entry landing_copied_entry = {.name = "landing.copied", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_copied),
    .fields = landing_copied_fields, .field_count = sizeof landing_copied_fields / sizeof landing_copied_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = LANDING_PLACE_BYTES_MOST};

const ev_entry landing_task_wanted_entry = {
    .name = "landing.task_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_task_wanted),
    .fields = landing_task_wanted_fields, .field_count = sizeof landing_task_wanted_fields / sizeof landing_task_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = LANDING_NAME_BYTES_MOST + LANDING_FOLDER_BYTES_MOST};
