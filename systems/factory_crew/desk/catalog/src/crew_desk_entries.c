#include "systems/factory_crew/desk/catalog/crew_desk_records.h"

static const ev_field crew_chat_picture_fields[] = {
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(crew_chat_picture, digest), .count = CREW_CHAT_DIGEST_BYTES},
};

static const ev_field crew_chat_piece_fields[] = {
    {.name = "words_digest", .scalar = EV_U8, .offset = offsetof(crew_chat_piece, words_digest), .count = CREW_CHAT_DIGEST_BYTES},
    {.name = "words_bytes", .scalar = EV_U32, .offset = offsetof(crew_chat_piece, words_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CREW_CHAT_ANSWER_HELD_MOST},
    {.name = "by_whom", .scalar = EV_U8, .offset = offsetof(crew_chat_piece, by_whom), .count = 1,
     .bounded = true, .low = CREW_CHAT_BY_PERSON, .high = CREW_CHAT_BY_FACTORY},
    {.name = "words_seal", .scalar = EV_U8, .offset = offsetof(crew_chat_piece, words_seal), .count = 1,
     .bounded = true, .low = CREW_CHAT_PLAIN_WORDS, .high = CREW_CHAT_SEAL_MOST},
    {.name = "pictures", .scalar = EV_U8, .offset = offsetof(crew_chat_piece, pictures), .count = 1,
     .bounded = true, .low = 0, .high = CREW_CHAT_PICTURES_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_chat_piece, reserved), .count = 1},
};

static const ev_field crew_chat_opened_fields[] = {
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_chat_opened, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item", .scalar = EV_U64, .offset = offsetof(crew_chat_opened, item), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(crew_chat_opened, project), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_chat_opened, reserved), .count = 4},
};

static const ev_field crew_chat_said_fields[] = {
    {.name = "talk", .scalar = EV_U64, .offset = offsetof(crew_chat_said, talk), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_chat_said, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item", .scalar = EV_U64, .offset = offsetof(crew_chat_said, item), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "words_digest", .scalar = EV_U8, .offset = offsetof(crew_chat_said, words_digest), .count = CREW_CHAT_DIGEST_BYTES},
    {.name = "words_bytes", .scalar = EV_U32, .offset = offsetof(crew_chat_said, words_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CREW_CHAT_WORDS_HELD_MOST},
    {.name = "pictures", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(crew_chat_said, pictures), .count = 1,
     .bounded = true, .low = 0, .high = CREW_CHAT_PICTURES_MOST},
    {.name = "device", .scalar = EV_U8, .offset = offsetof(crew_chat_said, device), .count = 1,
     .bounded = true, .low = CREW_CHAT_DEVICE_NOT_KNOWN, .high = CREW_CHAT_DEVICE_MOST},
    {.name = "words_seal", .scalar = EV_U8, .offset = offsetof(crew_chat_said, words_seal), .count = 1,
     .bounded = true, .low = CREW_CHAT_PLAIN_WORDS, .high = CREW_CHAT_SEAL_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_chat_said, reserved), .count = 1},
};

static const ev_field crew_chat_answer_wanted_fields[] = {
    {.name = "talk", .scalar = EV_U64, .offset = offsetof(crew_chat_answer_wanted, talk), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "said", .scalar = EV_U64, .offset = offsetof(crew_chat_answer_wanted, said), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item", .scalar = EV_U64, .offset = offsetof(crew_chat_answer_wanted, item), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "entries", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(crew_chat_answer_wanted, entries), .count = 1,
     .bounded = true, .low = 1, .high = CREW_CHAT_PIECES_MOST},
    {.name = "attempt", .scalar = EV_U8, .offset = offsetof(crew_chat_answer_wanted, attempt), .count = 1,
     .bounded = true, .low = 1, .high = CREW_CHAT_ATTEMPTS_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_chat_answer_wanted, reserved), .count = 6},
};

static const ev_field crew_chat_answered_fields[] = {
    {.name = "talk", .scalar = EV_U64, .offset = offsetof(crew_chat_answered, talk), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "said", .scalar = EV_U64, .offset = offsetof(crew_chat_answered, said), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(crew_chat_answered, run), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "words_digest", .scalar = EV_U8, .offset = offsetof(crew_chat_answered, words_digest), .count = CREW_CHAT_DIGEST_BYTES},
    {.name = "words_bytes", .scalar = EV_U32, .offset = offsetof(crew_chat_answered, words_bytes), .count = 1,
     .bounded = true, .low = 1, .high = CREW_CHAT_ANSWER_HELD_MOST},
    {.name = "cards", .scalar = EV_U8, .offset = offsetof(crew_chat_answered, cards), .count = 1,
     .bounded = true, .low = 0, .high = CREW_CHAT_CARDS_MOST},
    {.name = "worst_origin", .scalar = EV_U8, .offset = offsetof(crew_chat_answered, worst_origin), .count = 1,
     .bounded = true, .low = CREW_CHAT_FROM_OWNER, .high = CREW_CHAT_FROM_FOREIGN},
    {.name = "words_seal", .scalar = EV_U8, .offset = offsetof(crew_chat_answered, words_seal), .count = 1,
     .bounded = true, .low = CREW_CHAT_PLAIN_WORDS, .high = CREW_CHAT_SEAL_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_chat_answered, reserved), .count = 1},
};

static const ev_field crew_chat_unanswered_fields[] = {
    {.name = "talk", .scalar = EV_U64, .offset = offsetof(crew_chat_unanswered, talk), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "said", .scalar = EV_U64, .offset = offsetof(crew_chat_unanswered, said), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(crew_chat_unanswered, run), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(crew_chat_unanswered, until_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(crew_chat_unanswered, reason), .count = 1,
     .bounded = true, .low = CREW_CHAT_STOPPED, .high = CREW_CHAT_TALK_CLOSED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_chat_unanswered, reserved), .count = 7},
};

static const ev_field crew_chat_packed_fields[] = {
    {.name = "talk", .scalar = EV_U64, .offset = offsetof(crew_chat_packed, talk), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "first_entry", .scalar = EV_U64, .offset = offsetof(crew_chat_packed, first_entry), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "last_entry", .scalar = EV_U64, .offset = offsetof(crew_chat_packed, last_entry), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "page_digest", .scalar = EV_U8, .offset = offsetof(crew_chat_packed, page_digest), .count = CREW_CHAT_DIGEST_BYTES},
    {.name = "before_digest", .scalar = EV_U8, .offset = offsetof(crew_chat_packed, before_digest), .count = CREW_CHAT_DIGEST_BYTES},
};

static const ev_field crew_chat_closed_fields[] = {
    {.name = "talk", .scalar = EV_U64, .offset = offsetof(crew_chat_closed, talk), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_chat_closed, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(crew_chat_closed, why), .count = 1,
     .bounded = true, .low = CREW_CHAT_CLOSED_BY_PERSON, .high = CREW_CHAT_PERSON_GONE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_chat_closed, reserved), .count = 7},
};

const ev_entry crew_chat_opened_entry = {
    .name = "desk.chat_opened", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_chat_opened),
    .fields = crew_chat_opened_fields, .field_count = sizeof crew_chat_opened_fields / sizeof crew_chat_opened_fields[0]};

const ev_entry crew_chat_said_entry = {
    .name = "desk.chat_said", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_chat_said),
    .fields = crew_chat_said_fields, .field_count = sizeof crew_chat_said_fields / sizeof crew_chat_said_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = CREW_CHAT_PICTURES_MOST * sizeof(crew_chat_picture), .tail_record_bytes = sizeof(crew_chat_picture),
    .tail_fields = crew_chat_picture_fields, .tail_field_count = sizeof crew_chat_picture_fields / sizeof crew_chat_picture_fields[0]};

const ev_entry crew_chat_answer_wanted_entry = {
    .name = "desk.chat_answer_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_chat_answer_wanted),
    .fields = crew_chat_answer_wanted_fields, .field_count = sizeof crew_chat_answer_wanted_fields / sizeof crew_chat_answer_wanted_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = CREW_CHAT_PIECES_MOST * sizeof(crew_chat_piece), .tail_record_bytes = sizeof(crew_chat_piece),
    .tail_fields = crew_chat_piece_fields, .tail_field_count = sizeof crew_chat_piece_fields / sizeof crew_chat_piece_fields[0]};

const ev_entry crew_chat_answered_entry = {
    .name = "desk.chat_answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_chat_answered),
    .fields = crew_chat_answered_fields, .field_count = sizeof crew_chat_answered_fields / sizeof crew_chat_answered_fields[0]};

const ev_entry crew_chat_unanswered_entry = {
    .name = "desk.chat_unanswered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_chat_unanswered),
    .fields = crew_chat_unanswered_fields, .field_count = sizeof crew_chat_unanswered_fields / sizeof crew_chat_unanswered_fields[0]};

const ev_entry crew_chat_packed_entry = {
    .name = "desk.chat_packed", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_chat_packed),
    .fields = crew_chat_packed_fields, .field_count = sizeof crew_chat_packed_fields / sizeof crew_chat_packed_fields[0]};

const ev_entry crew_chat_closed_entry = {
    .name = "desk.chat_closed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_chat_closed),
    .fields = crew_chat_closed_fields, .field_count = sizeof crew_chat_closed_fields / sizeof crew_chat_closed_fields[0]};
