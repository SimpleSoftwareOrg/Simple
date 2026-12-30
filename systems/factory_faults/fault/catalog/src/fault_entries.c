#include "systems/factory_faults/fault/catalog/fault_catalog.h"
#include "systems/factory_faults/fault/catalog/fault_records.h"

static const ev_field fault_opened_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(fault_opened, item.seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(fault_opened, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(fault_opened, item.epoch), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "back.seq", .scalar = EV_U64, .offset = offsetof(fault_opened, back.seq), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "back.cluster", .scalar = EV_U32, .offset = offsetof(fault_opened, back.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "back.epoch", .scalar = EV_U32, .offset = offsetof(fault_opened, back.epoch), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(fault_opened, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item_number", .scalar = EV_U32, .offset = offsetof(fault_opened, item_number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "when", .scalar = EV_U8, .offset = offsetof(fault_opened, when), .count = 1, .bounded = true, .low = 1, .high = FAULT_WHEN_MOST},
    {.name = "seen", .scalar = EV_U8, .offset = offsetof(fault_opened, seen), .count = 1, .bounded = true, .low = 0, .high = FAULT_SEEN_MOST},
    {.name = "origin", .scalar = EV_U8, .offset = offsetof(fault_opened, origin), .count = 1, .bounded = true, .low = 1, .high = FAULT_FROM_FOREIGN},
    {.name = "public", .scalar = EV_U8, .offset = offsetof(fault_opened, public), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "later_1", .scalar = EV_U32, .offset = offsetof(fault_opened, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_opened_entry = {
    .name = "fault.opened", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_opened),
    .fields = fault_opened_fields, .field_count = sizeof fault_opened_fields / sizeof fault_opened_fields[0]};

static const ev_field fault_refused_fields[] = {
    {.name = "opened", .scalar = EV_U64, .offset = offsetof(fault_refused, opened), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(fault_refused, item.seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(fault_refused, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(fault_refused, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(fault_refused, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(fault_refused, reason), .count = 1, .bounded = true, .low = 1, .high = FAULT_REFUSED_MOST},
    {.name = "when", .scalar = EV_U8, .offset = offsetof(fault_refused, when), .count = 1, .bounded = true, .low = 1, .high = FAULT_WHEN_MOST},
    {.name = "public", .scalar = EV_U8, .offset = offsetof(fault_refused, public), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(fault_refused, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_refused_entry = {
    .name = "fault.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_refused),
    .fields = fault_refused_fields, .field_count = sizeof fault_refused_fields / sizeof fault_refused_fields[0]};

static const ev_field fault_kinded_fields[] = {
    {.name = "fault", .scalar = EV_U64, .offset = offsetof(fault_kinded, fault), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "kind", .scalar = EV_U64, .offset = offsetof(fault_kinded, kind), .count = 1},
    {.name = "writer", .scalar = EV_U64, .offset = offsetof(fault_kinded, writer), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(fault_kinded, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "tree", .scalar = EV_U8, .offset = offsetof(fault_kinded, tree), .count = FAULT_DIGEST_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(fault_kinded, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(fault_kinded, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_NAME_MOST},
    {.name = "tree_form", .scalar = EV_U8, .offset = offsetof(fault_kinded, tree_form), .count = 1,
     .bounded = true, .low = 0, .high = FAULT_TREE_ROWS},
    {.name = "written_by", .scalar = EV_U8, .offset = offsetof(fault_kinded, written_by), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_WRITTEN_MOST},
    {.name = "said_by", .scalar = EV_U8, .offset = offsetof(fault_kinded, said_by), .count = 1, .bounded = true, .low = 1, .high = FAULT_BY_PROGRAM},
    {.name = "origin", .scalar = EV_U8, .offset = offsetof(fault_kinded, origin), .count = 1, .bounded = true, .low = 1, .high = FAULT_FROM_FOREIGN},
    {.name = "later_1", .scalar = EV_U16, .offset = offsetof(fault_kinded, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(fault_kinded, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_kinded_entry = {
    .name = "fault.kinded", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_kinded),
    .fields = fault_kinded_fields, .field_count = sizeof fault_kinded_fields / sizeof fault_kinded_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FAULT_NAME_MOST};

static const ev_field fault_answered_fields[] = {
    {.name = "fault", .scalar = EV_U64, .offset = offsetof(fault_answered, fault), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(fault_answered, item.seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(fault_answered, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(fault_answered, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "check", .scalar = EV_U64, .offset = offsetof(fault_answered, check), .count = 1},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(fault_answered, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(fault_answered, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "check_name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(fault_answered, check_name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FAULT_CHECK_NAME_MOST},
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(fault_answered, answer), .count = 1, .bounded = true, .low = 1, .high = FAULT_ANSWER_MOST},
    {.name = "sees", .scalar = EV_U8, .offset = offsetof(fault_answered, sees), .count = 1, .bounded = true, .low = 0, .high = FAULT_SEES_MOST},
    {.name = "said_by", .scalar = EV_U8, .offset = offsetof(fault_answered, said_by), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_BY_PROGRAM},
    {.name = "origin", .scalar = EV_U8, .offset = offsetof(fault_answered, origin), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_FROM_FOREIGN},
    {.name = "later_1", .scalar = EV_U16, .offset = offsetof(fault_answered, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(fault_answered, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_answered_entry = {
    .name = "fault.answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_answered),
    .fields = fault_answered_fields, .field_count = sizeof fault_answered_fields / sizeof fault_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FAULT_CHECK_NAME_MOST};

static const ev_field fault_proven_fields[] = {
    {.name = "fault", .scalar = EV_U64, .offset = offsetof(fault_proven, fault), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "answered", .scalar = EV_U64, .offset = offsetof(fault_proven, answered), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "check", .scalar = EV_U64, .offset = offsetof(fault_proven, check), .count = 1},
    {.name = "check_version", .scalar = EV_U64, .offset = offsetof(fault_proven, check_version), .count = 1},
    {.name = "proof_bytes", .scalar = EV_U64, .offset = offsetof(fault_proven, proof_bytes), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "proof_hash", .scalar = EV_U8, .offset = offsetof(fault_proven, proof_hash), .count = FAULT_DIGEST_BYTES},
    {.name = "good", .scalar = EV_U32, .offset = offsetof(fault_proven, good), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "good_wanted", .scalar = EV_U32, .offset = offsetof(fault_proven, good_wanted), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(fault_proven, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "repeats", .scalar = EV_U16, .offset = offsetof(fault_proven, repeats), .count = 1, .bounded = true, .low = 0, .high = UINT16_MAX},
    {.name = "real_finds", .scalar = EV_U16, .offset = offsetof(fault_proven, real_finds), .count = 1, .bounded = true, .low = 0, .high = UINT16_MAX},
    {.name = "parts_wanted", .scalar = EV_U16, .offset = offsetof(fault_proven, parts_wanted), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "parts_held", .scalar = EV_U16, .offset = offsetof(fault_proven, parts_held), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "said_by", .scalar = EV_U8, .offset = offsetof(fault_proven, said_by), .count = 1, .bounded = true, .low = 1, .high = FAULT_BY_PROGRAM},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(fault_proven, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(fault_proven, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_proven_entry = {
    .name = "fault.proven", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_proven),
    .fields = fault_proven_fields, .field_count = sizeof fault_proven_fields / sizeof fault_proven_fields[0]};

static const ev_field fault_excuse_wanted_fields[] = {
    {.name = "fault", .scalar = EV_U64, .offset = offsetof(fault_excuse_wanted, fault), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(fault_excuse_wanted, item.seq), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(fault_excuse_wanted, item.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(fault_excuse_wanted, item.epoch), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(fault_excuse_wanted, run), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(fault_excuse_wanted, until_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(fault_excuse_wanted, person), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(fault_excuse_wanted, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item_number", .scalar = EV_U32, .offset = offsetof(fault_excuse_wanted, item_number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(fault_excuse_wanted, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FAULT_NAME_MOST},
    {.name = "reason_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(fault_excuse_wanted, reason_bytes), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_REASON_HELD_MOST},
    {.name = "reason_seal", .scalar = EV_U8, .offset = offsetof(fault_excuse_wanted, reason_seal), .count = 1,
     .bounded = true, .low = 0, .high = FAULT_SEAL_MOST},
    {.name = "said_by", .scalar = EV_U8, .offset = offsetof(fault_excuse_wanted, said_by), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_BY_PROGRAM},
    {.name = "origin", .scalar = EV_U8, .offset = offsetof(fault_excuse_wanted, origin), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_FROM_FOREIGN},
    {.name = "public", .scalar = EV_U8, .offset = offsetof(fault_excuse_wanted, public), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "asks", .scalar = EV_U8, .offset = offsetof(fault_excuse_wanted, asks), .count = 1, .bounded = true, .low = 1, .high = FAULT_ASKS_MOST},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(fault_excuse_wanted, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(fault_excuse_wanted, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_excuse_wanted_entry = {
    .name = "fault.excuse_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_excuse_wanted),
    .fields = fault_excuse_wanted_fields, .field_count = sizeof fault_excuse_wanted_fields / sizeof fault_excuse_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FAULT_NAME_MOST + FAULT_REASON_HELD_MOST};

static const ev_field fault_excused_fields[] = {
    {.name = "fault", .scalar = EV_U64, .offset = offsetof(fault_excused, fault), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "ask.seq", .scalar = EV_U64, .offset = offsetof(fault_excused, ask.seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "ask.cluster", .scalar = EV_U32, .offset = offsetof(fault_excused, ask.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "ask.epoch", .scalar = EV_U32, .offset = offsetof(fault_excused, ask.epoch), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(fault_excused, until_us), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(fault_excused, person), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "asks", .scalar = EV_U8, .offset = offsetof(fault_excused, asks), .count = 1, .bounded = true, .low = 1, .high = FAULT_ASKS_MOST},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(fault_excused, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(fault_excused, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_excused_entry = {
    .name = "fault.excused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_excused),
    .fields = fault_excused_fields, .field_count = sizeof fault_excused_fields / sizeof fault_excused_fields[0]};

static const ev_field fault_control_wanted_fields[] = {
    {.name = "fault", .scalar = EV_U64, .offset = offsetof(fault_control_wanted, fault), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(fault_control_wanted, item.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(fault_control_wanted, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(fault_control_wanted, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "kind", .scalar = EV_U64, .offset = offsetof(fault_control_wanted, kind), .count = 1},
    {.name = "writer", .scalar = EV_U64, .offset = offsetof(fault_control_wanted, writer), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "words_bytes", .scalar = EV_U64, .offset = offsetof(fault_control_wanted, words_bytes), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "words_hash", .scalar = EV_U8, .offset = offsetof(fault_control_wanted, words_hash), .count = FAULT_DIGEST_BYTES},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(fault_control_wanted, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item_number", .scalar = EV_U32, .offset = offsetof(fault_control_wanted, item_number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "round", .scalar = EV_U16, .offset = offsetof(fault_control_wanted, round), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(fault_control_wanted, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = FAULT_NAME_MOST},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(fault_control_wanted, what), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_WANTS_MOST},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(fault_control_wanted, why), .count = 1, .bounded = true, .low = 1, .high = FAULT_WHY_MOST},
    {.name = "origin", .scalar = EV_U8, .offset = offsetof(fault_control_wanted, origin), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_FROM_FOREIGN},
    {.name = "public", .scalar = EV_U8, .offset = offsetof(fault_control_wanted, public), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "later_1", .scalar = EV_U32, .offset = offsetof(fault_control_wanted, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(fault_control_wanted, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_control_wanted_entry = {
    .name = "fault.control_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_control_wanted),
    .fields = fault_control_wanted_fields, .field_count = sizeof fault_control_wanted_fields / sizeof fault_control_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FAULT_NAME_MOST};

static const ev_field fault_sweep_wanted_fields[] = {
    {.name = "kind", .scalar = EV_U64, .offset = offsetof(fault_sweep_wanted, kind), .count = 1},
    {.name = "first", .scalar = EV_U64, .offset = offsetof(fault_sweep_wanted, first), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "second", .scalar = EV_U64, .offset = offsetof(fault_sweep_wanted, second), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "writer_first", .scalar = EV_U64, .offset = offsetof(fault_sweep_wanted, writer_first), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "writer_second", .scalar = EV_U64, .offset = offsetof(fault_sweep_wanted, writer_second), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(fault_sweep_wanted, item.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(fault_sweep_wanted, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(fault_sweep_wanted, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "words_bytes", .scalar = EV_U64, .offset = offsetof(fault_sweep_wanted, words_bytes), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "words_hash", .scalar = EV_U8, .offset = offsetof(fault_sweep_wanted, words_hash), .count = FAULT_DIGEST_BYTES},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(fault_sweep_wanted, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "round", .scalar = EV_U16, .offset = offsetof(fault_sweep_wanted, round), .count = 1, .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(fault_sweep_wanted, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_NAME_MOST},
    {.name = "origin", .scalar = EV_U8, .offset = offsetof(fault_sweep_wanted, origin), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_FROM_FOREIGN},
    {.name = "public", .scalar = EV_U8, .offset = offsetof(fault_sweep_wanted, public), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "later_1", .scalar = EV_U16, .offset = offsetof(fault_sweep_wanted, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(fault_sweep_wanted, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_sweep_wanted_entry = {
    .name = "fault.sweep_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_sweep_wanted),
    .fields = fault_sweep_wanted_fields, .field_count = sizeof fault_sweep_wanted_fields / sizeof fault_sweep_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = FAULT_NAME_MOST};

static const ev_field fault_work_closed_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(fault_work_closed, item.seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(fault_work_closed, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(fault_work_closed, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "other.seq", .scalar = EV_U64, .offset = offsetof(fault_work_closed, other.seq), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "other.cluster", .scalar = EV_U32, .offset = offsetof(fault_work_closed, other.cluster), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "other.epoch", .scalar = EV_U32, .offset = offsetof(fault_work_closed, other.epoch), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "cause", .scalar = EV_U64, .offset = offsetof(fault_work_closed, cause), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(fault_work_closed, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "cause_kind", .scalar = EV_U8, .offset = offsetof(fault_work_closed, cause_kind), .count = 1,
     .bounded = true, .low = 0, .high = FAULT_CAUSE_MOST},
    {.name = "item_how", .scalar = EV_U8, .offset = offsetof(fault_work_closed, item_how), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_ITEM_HOW_MOST},
    {.name = "item_kind", .scalar = EV_U8, .offset = offsetof(fault_work_closed, item_kind), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_ITEM_KIND_MOST},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(fault_work_closed, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_work_closed_entry = {
    .name = "fault.work_closed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_work_closed),
    .fields = fault_work_closed_fields, .field_count = sizeof fault_work_closed_fields / sizeof fault_work_closed_fields[0]};

static const ev_field fault_wish_lost_fields[] = {
    {.name = "cause", .scalar = EV_U64, .offset = offsetof(fault_wish_lost, cause), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(fault_wish_lost, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "cause_kind", .scalar = EV_U8, .offset = offsetof(fault_wish_lost, cause_kind), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_CAUSE_MOST},
    {.name = "lost_by", .scalar = EV_U8, .offset = offsetof(fault_wish_lost, lost_by), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_LOST_MOST},
    {.name = "code", .scalar = EV_U8, .offset = offsetof(fault_wish_lost, code), .count = 1, .bounded = true, .low = 1, .high = FAULT_CODE_MOST},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(fault_wish_lost, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U64, .offset = offsetof(fault_wish_lost, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_wish_lost_entry = {
    .name = "fault.wish_lost", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_wish_lost),
    .fields = fault_wish_lost_fields, .field_count = sizeof fault_wish_lost_fields / sizeof fault_wish_lost_fields[0]};

static const ev_field fault_excuse_lost_fields[] = {
    {.name = "fault", .scalar = EV_U64, .offset = offsetof(fault_excuse_lost, fault), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(fault_excuse_lost, until_us), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "own", .scalar = EV_U32, .offset = offsetof(fault_excuse_lost, own), .count = 1, .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(fault_excuse_lost, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "asks", .scalar = EV_U8, .offset = offsetof(fault_excuse_lost, asks), .count = 1, .bounded = true, .low = 1, .high = FAULT_ASKS_MOST},
    {.name = "lost_by", .scalar = EV_U8, .offset = offsetof(fault_excuse_lost, lost_by), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_LOST_MOST},
    {.name = "code", .scalar = EV_U8, .offset = offsetof(fault_excuse_lost, code), .count = 1, .bounded = true, .low = 1, .high = FAULT_CODE_MOST},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(fault_excuse_lost, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(fault_excuse_lost, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_excuse_lost_entry = {
    .name = "fault.excuse_lost", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_excuse_lost),
    .fields = fault_excuse_lost_fields, .field_count = sizeof fault_excuse_lost_fields / sizeof fault_excuse_lost_fields[0]};

static const ev_field fault_work_undone_fields[] = {
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(fault_work_undone, item.seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(fault_work_undone, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(fault_work_undone, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "undone_why", .scalar = EV_U8, .offset = offsetof(fault_work_undone, undone_why), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_UNDONE_MOST},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(fault_work_undone, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U16, .offset = offsetof(fault_work_undone, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_3", .scalar = EV_U32, .offset = offsetof(fault_work_undone, later_3), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_work_undone_entry = {
    .name = "fault.work_undone", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_work_undone),
    .fields = fault_work_undone_fields, .field_count = sizeof fault_work_undone_fields / sizeof fault_work_undone_fields[0]};

static const ev_field fault_closed_fields[] = {
    {.name = "fault", .scalar = EV_U64, .offset = offsetof(fault_closed, fault), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(fault_closed, item.seq), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(fault_closed, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(fault_closed, item.epoch), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "because", .scalar = EV_U64, .offset = offsetof(fault_closed, because), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "check", .scalar = EV_U64, .offset = offsetof(fault_closed, check), .count = 1},
    {.name = "other", .scalar = EV_U64, .offset = offsetof(fault_closed, other), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(fault_closed, until_us), .count = 1, .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "kind", .scalar = EV_U64, .offset = offsetof(fault_closed, kind), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(fault_closed, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(fault_closed, how), .count = 1, .bounded = true, .low = 1, .high = FAULT_HOW_MOST},
    {.name = "how_before", .scalar = EV_U8, .offset = offsetof(fault_closed, how_before), .count = 1,
     .bounded = true, .low = 0, .high = FAULT_HOW_MOST},
    {.name = "seen", .scalar = EV_U8, .offset = offsetof(fault_closed, seen), .count = 1, .bounded = true, .low = 0, .high = FAULT_SEEN_MOST},
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(fault_closed, answer), .count = 1, .bounded = true, .low = 0, .high = FAULT_ANSWER_MOST},
    {.name = "sees", .scalar = EV_U8, .offset = offsetof(fault_closed, sees), .count = 1, .bounded = true, .low = 0, .high = FAULT_SEES_MOST},
    {.name = "public", .scalar = EV_U8, .offset = offsetof(fault_closed, public), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "later_1", .scalar = EV_U16, .offset = offsetof(fault_closed, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "later_2", .scalar = EV_U32, .offset = offsetof(fault_closed, later_2), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_closed_entry = {
    .name = "fault.closed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_closed),
    .fields = fault_closed_fields, .field_count = sizeof fault_closed_fields / sizeof fault_closed_fields[0]};

static const ev_field fault_opened_again_fields[] = {
    {.name = "fault", .scalar = EV_U64, .offset = offsetof(fault_opened_again, fault), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.seq", .scalar = EV_U64, .offset = offsetof(fault_opened_again, item.seq), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item.cluster", .scalar = EV_U32, .offset = offsetof(fault_opened_again, item.cluster), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "item.epoch", .scalar = EV_U32, .offset = offsetof(fault_opened_again, item.epoch), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "closed", .scalar = EV_U64, .offset = offsetof(fault_opened_again, closed), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(fault_opened_again, until_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(fault_opened_again, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reopened_by", .scalar = EV_U8, .offset = offsetof(fault_opened_again, reopened_by), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_AGAIN_MOST},
    {.name = "public", .scalar = EV_U8, .offset = offsetof(fault_opened_again, public), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "later_1", .scalar = EV_U16, .offset = offsetof(fault_opened_again, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_opened_again_entry = {
    .name = "fault.opened_again", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_opened_again),
    .fields = fault_opened_again_fields, .field_count = sizeof fault_opened_again_fields / sizeof fault_opened_again_fields[0]};

static const ev_field fault_guard_failed_fields[] = {
    {.name = "fault", .scalar = EV_U64, .offset = offsetof(fault_guard_failed, fault), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "again", .scalar = EV_U64, .offset = offsetof(fault_guard_failed, again), .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "check", .scalar = EV_U64, .offset = offsetof(fault_guard_failed, check), .count = 1},
    {.name = "check_version", .scalar = EV_U64, .offset = offsetof(fault_guard_failed, check_version), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(fault_guard_failed, project), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(fault_guard_failed, answer), .count = 1,
     .bounded = true, .low = 1, .high = FAULT_ANSWER_MOST},
    {.name = "sees", .scalar = EV_U8, .offset = offsetof(fault_guard_failed, sees), .count = 1, .bounded = true, .low = 0, .high = FAULT_SEES_MOST},
    {.name = "public", .scalar = EV_U8, .offset = offsetof(fault_guard_failed, public), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "later_1", .scalar = EV_U8, .offset = offsetof(fault_guard_failed, later_1), .count = 1, .bounded = true, .low = 0, .high = 0},
};

const ev_entry fault_guard_failed_entry = {
    .name = "fault.guard_failed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(fault_guard_failed),
    .fields = fault_guard_failed_fields, .field_count = sizeof fault_guard_failed_fields / sizeof fault_guard_failed_fields[0]};
