#include "lib/mod/landing/catalog/landing_catalog.h"

static const ev_field landing_brought_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(landing_brought, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(landing_brought, item.cluster), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(landing_brought, item.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "run.seq", .scalar = EV_U64, .offset = offsetof(landing_brought, run.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "run.cluster", .scalar = EV_U32, .offset = offsetof(landing_brought, run.cluster), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "run.epoch", .scalar = EV_U32, .offset = offsetof(landing_brought, run.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(landing_brought, answer_to), .count = 1},
    {.name = "word", .scalar = EV_U64, .offset = offsetof(landing_brought, word), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(landing_brought, commit), .count = LANDING_DIGEST_BYTES},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(landing_brought, tree), .count = LANDING_DIGEST_BYTES},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_brought, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(landing_brought, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "takes_back", .scalar = EV_U32, .offset = offsetof(landing_brought, takes_back), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "folders_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_brought, folders_bytes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_FOLDERS_BYTES_MOST},
    {.name = "word_kind", .scalar = EV_U8, .offset = offsetof(landing_brought, word_kind), .count = 1, .bounded = true, .low = 0, .high = LANDING_ROOM_FEW},
    {.name = "folders", .scalar = EV_U8, .offset = offsetof(landing_brought, folders), .count = 1, .bounded = true, .low = 0, .high = LANDING_FOLDERS_MOST},
    {.name = "class", .scalar = EV_U8, .offset = offsetof(landing_brought, class), .count = 1, .bounded = true, .low = 0, .high = LANDING_CLASS_PRODUCTION},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(landing_brought, source), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_brought, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "tree_kind", .scalar = EV_U8, .offset = offsetof(landing_brought, tree_kind), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U32, .offset = offsetof(landing_brought, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_offered_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(landing_offered, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(landing_offered, item.cluster), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(landing_offered, item.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "run.seq", .scalar = EV_U64, .offset = offsetof(landing_offered, run.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "run.cluster", .scalar = EV_U32, .offset = offsetof(landing_offered, run.cluster), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "run.epoch", .scalar = EV_U32, .offset = offsetof(landing_offered, run.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "brought", .scalar = EV_U64, .offset = offsetof(landing_offered, brought), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "word", .scalar = EV_U64, .offset = offsetof(landing_offered, word), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(landing_offered, commit), .count = LANDING_DIGEST_BYTES},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(landing_offered, tree), .count = LANDING_DIGEST_BYTES},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_offered, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_offered, change), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_offered, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(landing_offered, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "takes_back", .scalar = EV_U32, .offset = offsetof(landing_offered, takes_back), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "folders_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_offered, folders_bytes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_FOLDERS_BYTES_MOST},
    {.name = "word_kind", .scalar = EV_U8, .offset = offsetof(landing_offered, word_kind), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "folders", .scalar = EV_U8, .offset = offsetof(landing_offered, folders), .count = 1, .bounded = true, .low = 0, .high = LANDING_FOLDERS_MOST},
    {.name = "class", .scalar = EV_U8, .offset = offsetof(landing_offered, class), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(landing_offered, source), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_offered, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "tree_kind", .scalar = EV_U8, .offset = offsetof(landing_offered, tree_kind), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U32, .offset = offsetof(landing_offered, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_agreed_fields[] = {
    {.name = "run.seq", .scalar = EV_U64, .offset = offsetof(landing_agreed, run.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "run.cluster", .scalar = EV_U32, .offset = offsetof(landing_agreed, run.cluster), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "run.epoch", .scalar = EV_U32, .offset = offsetof(landing_agreed, run.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "settled.seq", .scalar = EV_U64, .offset = offsetof(landing_agreed, settled.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "settled.cluster", .scalar = EV_U32, .offset = offsetof(landing_agreed, settled.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "settled.epoch", .scalar = EV_U32, .offset = offsetof(landing_agreed, settled.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(landing_agreed, answer_to), .count = 1},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(landing_agreed, commit), .count = LANDING_DIGEST_BYTES},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_agreed, change), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_agreed, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(landing_agreed, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "takes_back", .scalar = EV_U32, .offset = offsetof(landing_agreed, takes_back), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "folders_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_agreed, folders_bytes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_FOLDERS_BYTES_MOST},
    {.name = "folders", .scalar = EV_U8, .offset = offsetof(landing_agreed, folders), .count = 1, .bounded = true, .low = 0, .high = LANDING_FOLDERS_MOST},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(landing_agreed, kind), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "role", .scalar = EV_U8, .offset = offsetof(landing_agreed, role), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_agreed, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "class", .scalar = EV_U8, .offset = offsetof(landing_agreed, class), .count = 1, .bounded = true, .low = 0, .high = LANDING_ROOM_FEW},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_agreed, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_agreed, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_agreed, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_not_agreed_fields[] = {
    {.name = "run.seq", .scalar = EV_U64, .offset = offsetof(landing_not_agreed, run.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "run.cluster", .scalar = EV_U32, .offset = offsetof(landing_not_agreed, run.cluster), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "run.epoch", .scalar = EV_U32, .offset = offsetof(landing_not_agreed, run.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "settled.seq", .scalar = EV_U64, .offset = offsetof(landing_not_agreed, settled.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "settled.cluster", .scalar = EV_U32, .offset = offsetof(landing_not_agreed, settled.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "settled.epoch", .scalar = EV_U32, .offset = offsetof(landing_not_agreed, settled.epoch), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(landing_not_agreed, answer_to), .count = 1},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(landing_not_agreed, commit), .count = LANDING_DIGEST_BYTES},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_not_agreed, change), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_not_agreed, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(landing_not_agreed, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(landing_not_agreed, why), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_not_agreed, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "later_1", .scalar = EV_U16, .offset = offsetof(landing_not_agreed, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_not_agreed, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_not_agreed, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_wished_fields[] = {
    {.name = "act.seq", .scalar = EV_U64, .offset = offsetof(landing_wished, act.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "act.cluster", .scalar = EV_U32, .offset = offsetof(landing_wished, act.cluster), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "act.epoch", .scalar = EV_U32, .offset = offsetof(landing_wished, act.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(landing_wished, answer_to), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(landing_wished, person), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_wished, change), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_wished, version), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(landing_wished, what), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(landing_wished, reason), .count = 1, .bounded = true, .low = 0, .high = LANDING_ROOM_SOME},
    {.name = "later_1", .scalar = EV_U16, .offset = offsetof(landing_wished, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_wished, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_wished, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_answered_fields[] = {
    {.name = "about", .scalar = EV_U64, .offset = offsetof(landing_answered, about), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "answer_to", .scalar = EV_U64, .offset = offsetof(landing_answered, answer_to), .count = 1},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_answered, change), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_answered, version), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(landing_answered, result), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(landing_answered, why), .count = 1, .bounded = true, .low = 0, .high = LANDING_ROOM_MANY},
    {.name = "later_1", .scalar = EV_U16, .offset = offsetof(landing_answered, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_answered, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_joined_fields[] = {
    {.name = "seat", .scalar = EV_U32, .offset = offsetof(landing_joined, seat), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_joined, change), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_joined, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_joined, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "class", .scalar = EV_U8, .offset = offsetof(landing_joined, class), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "alone", .scalar = EV_U8, .offset = offsetof(landing_joined, alone), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "later_1", .scalar = EV_U16, .offset = offsetof(landing_joined, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_joined, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_joined, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_4", .scalar = EV_U32, .offset = offsetof(landing_joined, later_4), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_put_first_fields[] = {
    {.name = "wish", .scalar = EV_U64, .offset = offsetof(landing_put_first, wish), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "seat", .scalar = EV_U32, .offset = offsetof(landing_put_first, seat), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_put_first, change), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_put_first, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_put_first, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "later_1", .scalar = EV_U32, .offset = offsetof(landing_put_first, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_put_first, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_held_fields[] = {
    {.name = "seat", .scalar = EV_U32, .offset = offsetof(landing_held, seat), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_held, change), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_held, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "behind", .scalar = EV_U32, .offset = offsetof(landing_held, behind), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_held, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(landing_held, why), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_held, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(landing_held, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_held, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_4", .scalar = EV_U32, .offset = offsetof(landing_held, later_4), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_left_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(landing_left, item.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(landing_left, item.cluster), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(landing_left, item.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(landing_left, tree), .count = LANDING_DIGEST_BYTES},
    {.name = "proof", .scalar = EV_U8, .offset = offsetof(landing_left, proof), .count = LANDING_DIGEST_BYTES},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_left, change), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_left, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "seat", .scalar = EV_U32, .offset = offsetof(landing_left, seat), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(landing_left, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "other_change", .scalar = EV_U32, .offset = offsetof(landing_left, other_change), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "other_version", .scalar = EV_U32, .offset = offsetof(landing_left, other_version), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_left, landing), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(landing_left, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "check", .scalar = EV_U32, .offset = offsetof(landing_left, check), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "proof_bytes", .scalar = EV_U32, .offset = offsetof(landing_left, proof_bytes), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "took_ms", .scalar = EV_U32, .offset = offsetof(landing_left, took_ms), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "usual_ms", .scalar = EV_U32, .offset = offsetof(landing_left, usual_ms), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "reds", .scalar = EV_U32, .offset = offsetof(landing_left, reds), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "greens", .scalar = EV_U32, .offset = offsetof(landing_left, greens), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "reds_ahead", .scalar = EV_U32, .offset = offsetof(landing_left, reds_ahead), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "greens_ahead", .scalar = EV_U32, .offset = offsetof(landing_left, greens_ahead), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_left, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_NAME_BYTES_MOST},
    {.name = "folder_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_left, folder_bytes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_FOLDER_BYTES_MOST},
    {.name = "paths_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_left, paths_bytes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_PATHS_BYTES_MOST},
    {.name = "more_paths", .scalar = EV_U16, .offset = offsetof(landing_left, more_paths), .count = 1, .bounded = true, .low = 0, .high = UINT16_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(landing_left, why), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "costs", .scalar = EV_U8, .offset = offsetof(landing_left, costs), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "refusal", .scalar = EV_U8, .offset = offsetof(landing_left, refusal), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_left, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "later_1", .scalar = EV_U32, .offset = offsetof(landing_left, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_fit_row_fields[] = {
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(landing_fit_row, commit), .count = LANDING_DIGEST_BYTES},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_fit_row, change), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_fit_row, version), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
};

static const ev_field landing_fit_wanted_fields[] = {
    {.name = "on_commit", .scalar = EV_U8, .offset = offsetof(landing_fit_wanted, on_commit), .count = LANDING_DIGEST_BYTES},
    {.name = "question", .scalar = EV_U8, .offset = offsetof(landing_fit_wanted, question), .count = LANDING_DIGEST_BYTES},
    {.name = "landing", .scalar = EV_U32, .offset = offsetof(landing_fit_wanted, landing), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "takes_back", .scalar = EV_U32, .offset = offsetof(landing_fit_wanted, takes_back), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "on_landing", .scalar = EV_U32, .offset = offsetof(landing_fit_wanted, on_landing), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "changes", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(landing_fit_wanted, changes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_STACK_MOST},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(landing_fit_wanted, what), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_fit_wanted, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_fit_wanted, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_fit_wanted, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_fit_wanted, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_run_over_fields[] = {
    {.name = "order", .scalar = EV_U64, .offset = offsetof(landing_run_over, order), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "order_digest", .scalar = EV_U8, .offset = offsetof(landing_run_over, order_digest), .count = LANDING_DIGEST_BYTES},
    {.name = "output", .scalar = EV_U8, .offset = offsetof(landing_run_over, output), .count = LANDING_DIGEST_BYTES},
    {.name = "output_bytes", .scalar = EV_U32, .offset = offsetof(landing_run_over, output_bytes), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "ran_ms", .scalar = EV_U32, .offset = offsetof(landing_run_over, ran_ms), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "try", .scalar = EV_U32, .offset = offsetof(landing_run_over, try), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "exit_code", .scalar = EV_U8, .offset = offsetof(landing_run_over, exit_code), .count = 1, .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(landing_run_over, how), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "cut", .scalar = EV_U8, .offset = offsetof(landing_run_over, cut), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(landing_run_over, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_run_over, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(landing_run_over, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
};

static const ev_field landing_fitted_fields[] = {
    {.name = "wanted", .scalar = EV_U64, .offset = offsetof(landing_fitted, wanted), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(landing_fitted, tree), .count = LANDING_DIGEST_BYTES},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(landing_fitted, commit), .count = LANDING_DIGEST_BYTES},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(landing_fitted, change), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(landing_fitted, version), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "other_change", .scalar = EV_U32, .offset = offsetof(landing_fitted, other_change), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "other_version", .scalar = EV_U32, .offset = offsetof(landing_fitted, other_version), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "takes_back", .scalar = EV_U32, .offset = offsetof(landing_fitted, takes_back), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "on_landing", .scalar = EV_U32, .offset = offsetof(landing_fitted, on_landing), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "built_on_landing", .scalar = EV_U32, .offset = offsetof(landing_fitted, built_on_landing), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "paths_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_fitted, paths_bytes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_PATHS_BYTES_MOST},
    {.name = "more_paths", .scalar = EV_U16, .offset = offsetof(landing_fitted, more_paths), .count = 1, .bounded = true, .low = 0, .high = UINT16_MAX},
    {.name = "folders_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(landing_fitted, folders_bytes), .count = 1,
     .bounded = true, .low = 0, .high = LANDING_PATHS_BYTES_MOST},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(landing_fitted, step), .count = 1, .bounded = true, .low = 1, .high = LANDING_STACK_MOST},
    {.name = "steps", .scalar = EV_U8, .offset = offsetof(landing_fitted, steps), .count = 1, .bounded = true, .low = 1, .high = LANDING_STACK_MOST},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(landing_fitted, result), .count = 1, .bounded = true, .low = 1, .high = LANDING_ROOM_FEW},
    {.name = "built_on", .scalar = EV_U8, .offset = offsetof(landing_fitted, built_on), .count = 1, .bounded = true, .low = 0, .high = LANDING_ROOM_FEW},
    {.name = "layout", .scalar = EV_U8, .offset = offsetof(landing_fitted, layout), .count = 1, .bounded = true, .low = 0, .high = LANDING_ROOM_FEW},
    {.name = "protected", .scalar = EV_U8, .offset = offsetof(landing_fitted, protected), .count = 1, .bounded = true, .low = 0, .high = LANDING_ROOM_FEW},
    {.name = "id_bytes", .scalar = EV_U8, .offset = offsetof(landing_fitted, id_bytes), .count = 1,
     .bounded = true, .low = LANDING_ID_BYTES_LEAST, .high = LANDING_DIGEST_BYTES},
    {.name = "tree_kind", .scalar = EV_U8, .offset = offsetof(landing_fitted, tree_kind), .count = 1, .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "later_1", .scalar = EV_U16, .offset = offsetof(landing_fitted, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(landing_fitted, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry landing_brought_entry = {.name = "landing.brought", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_brought),
    .fields = landing_brought_fields, .field_count = sizeof landing_brought_fields / sizeof landing_brought_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = LANDING_FOLDERS_BYTES_MOST};

const ev_entry landing_offered_entry = {.name = "landing.offered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_offered),
    .fields = landing_offered_fields, .field_count = sizeof landing_offered_fields / sizeof landing_offered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = LANDING_FOLDERS_BYTES_MOST};

const ev_entry landing_agreed_entry = {.name = "landing.agreed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_agreed),
    .fields = landing_agreed_fields, .field_count = sizeof landing_agreed_fields / sizeof landing_agreed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = LANDING_FOLDERS_BYTES_MOST};

const ev_entry landing_not_agreed_entry = {.name = "landing.not_agreed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_not_agreed),
    .fields = landing_not_agreed_fields, .field_count = sizeof landing_not_agreed_fields / sizeof landing_not_agreed_fields[0]};

const ev_entry landing_wished_entry = {.name = "landing.wished", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_wished),
    .fields = landing_wished_fields, .field_count = sizeof landing_wished_fields / sizeof landing_wished_fields[0]};

const ev_entry landing_answered_entry = {.name = "landing.answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_answered),
    .fields = landing_answered_fields, .field_count = sizeof landing_answered_fields / sizeof landing_answered_fields[0]};

const ev_entry landing_joined_entry = {.name = "landing.joined", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_joined),
    .fields = landing_joined_fields, .field_count = sizeof landing_joined_fields / sizeof landing_joined_fields[0]};

const ev_entry landing_put_first_entry = {.name = "landing.put_first", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_put_first),
    .fields = landing_put_first_fields, .field_count = sizeof landing_put_first_fields / sizeof landing_put_first_fields[0]};

const ev_entry landing_held_entry = {.name = "landing.held", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_held),
    .fields = landing_held_fields, .field_count = sizeof landing_held_fields / sizeof landing_held_fields[0]};

const ev_entry landing_left_entry = {.name = "landing.left", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_left),
    .fields = landing_left_fields, .field_count = sizeof landing_left_fields / sizeof landing_left_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = LANDING_NAME_BYTES_MOST + LANDING_FOLDER_BYTES_MOST + LANDING_PATHS_BYTES_MOST};

const ev_entry landing_fit_wanted_entry = {.name = "landing.fit_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_fit_wanted),
    .fields = landing_fit_wanted_fields, .field_count = sizeof landing_fit_wanted_fields / sizeof landing_fit_wanted_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = LANDING_STACK_MOST * sizeof(landing_fit_row), .tail_record_bytes = sizeof(landing_fit_row),
    .tail_fields = landing_fit_row_fields, .tail_field_count = sizeof landing_fit_row_fields / sizeof landing_fit_row_fields[0]};

const ev_entry landing_run_over_entry = {.name = "landing.run_over", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_run_over),
    .fields = landing_run_over_fields, .field_count = sizeof landing_run_over_fields / sizeof landing_run_over_fields[0]};

const ev_entry landing_fitted_entry = {.name = "landing.fitted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(landing_fitted),
    .fields = landing_fitted_fields, .field_count = sizeof landing_fitted_fields / sizeof landing_fitted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = LANDING_PATHS_BYTES_MOST + LANDING_PATHS_BYTES_MOST};
