#include "systems/factory_crew/talk/catalog/crew_talk_records.h"

static const ev_field crew_talk_said_fields[] = {
    {.name = "from_run", .scalar = EV_U64, .offset = offsetof(crew_talk_said, from_run), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "item", .scalar = EV_U64, .offset = offsetof(crew_talk_said, item), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "goal", .scalar = EV_U64, .offset = offsetof(crew_talk_said, goal), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "about", .scalar = EV_U64, .offset = offsetof(crew_talk_said, about), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(crew_talk_said, until_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(crew_talk_said, text_bytes), .count = 1,
     .bounded = true, .low = 1, .high = CREW_TALK_TEXT_MOST},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(crew_talk_said, kind), .count = 1,
     .bounded = true, .low = CREW_TALK_INTERFACE, .high = CREW_TALK_HANDOVER},
    {.name = "choices", .scalar = EV_U8, .offset = offsetof(crew_talk_said, choices), .count = 1,
     .bounded = true, .low = 0, .high = CREW_TALK_CHOICES_MOST},
    {.name = "default_choice", .scalar = EV_U8, .offset = offsetof(crew_talk_said, default_choice), .count = 1,
     .bounded = true, .low = 0, .high = CREW_TALK_CHOICES_MOST},
    {.name = "can_undo", .scalar = EV_U8, .offset = offsetof(crew_talk_said, can_undo), .count = 1,
     .bounded = true, .low = CREW_TALK_UNDO_NOT_ASKED, .high = CREW_TALK_UNDO_NO},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_talk_said, reserved), .count = 2},
};

static const ev_field crew_talk_refused_fields[] = {
    {.name = "from_run", .scalar = EV_U64, .offset = offsetof(crew_talk_refused, from_run), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "said", .scalar = EV_U64, .offset = offsetof(crew_talk_refused, said), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(crew_talk_refused, reason), .count = 1,
     .bounded = true, .low = CREW_TALK_TOO_MANY, .high = CREW_TALK_NOT_ASKED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_talk_refused, reserved), .count = 7},
};

static const ev_field crew_talk_given_fields[] = {
    {.name = "said", .scalar = EV_U64, .offset = offsetof(crew_talk_given, said), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(crew_talk_given, run), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(crew_talk_given, how), .count = 1,
     .bounded = true, .low = CREW_TALK_WITH_ANSWER, .high = CREW_TALK_WITH_BRIEF},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_talk_given, reserved), .count = 7},
};

static const ev_field crew_talk_answered_fields[] = {
    {.name = "said", .scalar = EV_U64, .offset = offsetof(crew_talk_answered, said), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "author", .scalar = EV_U64, .offset = offsetof(crew_talk_answered, author), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(crew_talk_answered, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CREW_TALK_TEXT_MOST},
    {.name = "by_whom", .scalar = EV_U8, .offset = offsetof(crew_talk_answered, by_whom), .count = 1,
     .bounded = true, .low = CREW_TALK_BY_PERSON, .high = CREW_TALK_BY_DEFAULT},
    {.name = "choice", .scalar = EV_U8, .offset = offsetof(crew_talk_answered, choice), .count = 1,
     .bounded = true, .low = 0, .high = CREW_TALK_CHOICES_MOST},
    {.name = "text_seal", .scalar = EV_U8, .offset = offsetof(crew_talk_answered, text_seal), .count = 1,
     .bounded = true, .low = CREW_TALK_PLAIN_TEXT, .high = CREW_TALK_SEAL_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_talk_answered, reserved), .count = 3},
};

static const ev_field crew_wait_asked_fields[] = {
    {.name = "run", .scalar = EV_U64, .offset = offsetof(crew_wait_asked, run), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "key", .scalar = EV_U64, .offset = offsetof(crew_wait_asked, key), .count = 1},
    {.name = "about", .scalar = EV_U64, .offset = offsetof(crew_wait_asked, about), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "warm_s", .scalar = EV_U32, .offset = offsetof(crew_wait_asked, warm_s), .count = 1},
    {.name = "context_tokens", .scalar = EV_U32, .offset = offsetof(crew_wait_asked, context_tokens), .count = 1},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(crew_wait_asked, what), .count = 1,
     .bounded = true, .low = CREW_WAIT_FOR_MESSAGE, .high = CREW_WAIT_FOR_LIMIT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_wait_asked, reserved), .count = 7},
};

static const ev_field crew_wait_over_fields[] = {
    {.name = "run", .scalar = EV_U64, .offset = offsetof(crew_wait_over, run), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "key", .scalar = EV_U64, .offset = offsetof(crew_wait_over, key), .count = 1},
    {.name = "result", .scalar = EV_U64, .offset = offsetof(crew_wait_over, result), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(crew_wait_over, why), .count = 1,
     .bounded = true, .low = CREW_WAIT_HAPPENED, .high = CREW_WAIT_GONE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_wait_over, reserved), .count = 7},
};

static const ev_field crew_tool_called_fields[] = {
    {.name = "run", .scalar = EV_U64, .offset = offsetof(crew_tool_called, run), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "step", .scalar = EV_U64, .offset = offsetof(crew_tool_called, step), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "call_bytes", .scalar = EV_U32, .offset = offsetof(crew_tool_called, call_bytes), .count = 1},
    {.name = "tool", .scalar = EV_U16, .offset = offsetof(crew_tool_called, tool), .count = 1},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(crew_tool_called, result), .count = 1,
     .bounded = true, .low = CREW_TOOL_DONE, .high = CREW_TOOL_NOT_ALLOWED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_tool_called, reserved), .count = 1},
};

const ev_entry crew_talk_said_entry = {
    .name = "talk.said", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_talk_said),
    .fields = crew_talk_said_fields, .field_count = sizeof crew_talk_said_fields / sizeof crew_talk_said_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CREW_TALK_TEXT_MOST};

const ev_entry crew_talk_refused_entry = {
    .name = "talk.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_talk_refused),
    .fields = crew_talk_refused_fields, .field_count = sizeof crew_talk_refused_fields / sizeof crew_talk_refused_fields[0]};

const ev_entry crew_talk_given_entry = {
    .name = "talk.given", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_talk_given),
    .fields = crew_talk_given_fields, .field_count = sizeof crew_talk_given_fields / sizeof crew_talk_given_fields[0]};

const ev_entry crew_talk_answered_entry = {
    .name = "talk.answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_talk_answered),
    .fields = crew_talk_answered_fields, .field_count = sizeof crew_talk_answered_fields / sizeof crew_talk_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CREW_TALK_TEXT_MOST};

const ev_entry crew_wait_asked_entry = {
    .name = "talk.wait_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_wait_asked),
    .fields = crew_wait_asked_fields, .field_count = sizeof crew_wait_asked_fields / sizeof crew_wait_asked_fields[0]};

const ev_entry crew_wait_over_entry = {
    .name = "talk.wait_over", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_wait_over),
    .fields = crew_wait_over_fields, .field_count = sizeof crew_wait_over_fields / sizeof crew_wait_over_fields[0]};

const ev_entry crew_tool_called_entry = {
    .name = "talk.tool_called", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_tool_called),
    .fields = crew_tool_called_fields, .field_count = sizeof crew_tool_called_fields / sizeof crew_tool_called_fields[0]};
