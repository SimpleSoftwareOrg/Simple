#include "lib/mod/notice/catalog/notice_catalog.h"

static const ev_field notice_raise_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(notice_raise, subject), .count = NOTICE_SUBJECT_BYTES},
    {.name = "source", .scalar = EV_U64, .offset = offsetof(notice_raise, source), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "opens_number", .scalar = EV_U64, .offset = offsetof(notice_raise, opens_number), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_raise, person), .count = 1},
    {.name = "place", .scalar = EV_U32, .offset = offsetof(notice_raise, place), .count = 1},
    {.name = "until_s", .scalar = EV_U32, .offset = offsetof(notice_raise, until_s), .count = 1},
    {.name = "holds_up", .scalar = EV_U32, .offset = offsetof(notice_raise, holds_up), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(notice_raise, project), .count = 1},
    {.name = "text_person", .scalar = EV_U32, .offset = offsetof(notice_raise, text_person), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(notice_raise, kind), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notice_raise, title_bytes), .count = 1,
     .bounded = true, .low = 1, .high = NOTICE_TITLE_HELD_MOST},
    {.name = "words_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notice_raise, words_bytes), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_WORDS_HELD_MOST},
    {.name = "choices_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notice_raise, choices_bytes), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_CHOICES_BYTES_MOST},
    {.name = "source_system", .scalar = EV_U8, .offset = offsetof(notice_raise, source_system), .count = 1,
     .bounded = true, .low = 1, .high = NOTICE_SYSTEM_MOST},
    {.name = "opens", .scalar = EV_U8, .offset = offsetof(notice_raise, opens), .count = 1},
    {.name = "facts", .scalar = EV_U8, .offset = offsetof(notice_raise, facts), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_FACTS_ALL},
    {.name = "choices", .scalar = EV_U8, .offset = offsetof(notice_raise, choices), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_CHOICES_MOST},
    {.name = "proposal", .scalar = EV_U8, .offset = offsetof(notice_raise, proposal), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_CHOICES_MOST},
    {.name = "can_undo", .scalar = EV_U8, .offset = offsetof(notice_raise, can_undo), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "text_seal", .scalar = EV_U8, .offset = offsetof(notice_raise, text_seal), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(notice_raise, state), .count = 1,
     .bounded = true, .low = NOTICE_STATE_NOT_KNOWN, .high = NOTICE_STATE_COPY},
    {.name = "words_seal", .scalar = EV_U8, .offset = offsetof(notice_raise, words_seal), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(notice_raise, spare_bytes), .count = 3,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(notice_raise, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_over_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(notice_over, subject), .count = NOTICE_SUBJECT_BYTES},
    {.name = "source", .scalar = EV_U64, .offset = offsetof(notice_over, source), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_over, person), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(notice_over, kind), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "source_system", .scalar = EV_U8, .offset = offsetof(notice_over, source_system), .count = 1,
     .bounded = true, .low = 1, .high = NOTICE_SYSTEM_MOST},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(notice_over, how), .count = 1,
     .bounded = true, .low = NOTICE_HOW_OVER, .high = NOTICE_HOW_SILENCE},
};

static const ev_field notice_answer_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(notice_answer, number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "act", .scalar = EV_U64, .offset = offsetof(notice_answer, act), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_answer, person), .count = 1},
    {.name = "change", .scalar = EV_U16, .offset = offsetof(notice_answer, change), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notice_answer, note_bytes), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_NOTE_HELD_MOST},
    {.name = "choice", .scalar = EV_U8, .offset = offsetof(notice_answer, choice), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_CHOICES_MOST},
    {.name = "way", .scalar = EV_U8, .offset = offsetof(notice_answer, way), .count = 1,
     .bounded = true, .low = NOTICE_WAY_OWN, .high = NOTICE_WAY_LEAD},
    {.name = "text_seal", .scalar = EV_U8, .offset = offsetof(notice_answer, text_seal), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(notice_answer, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(notice_answer, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_later_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(notice_later, number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_later, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "until_s", .scalar = EV_U32, .offset = offsetof(notice_later, until_s), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
};

static const ev_field notice_habits_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_habits, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "night_from", .scalar = EV_U16, .offset = offsetof(notice_habits, night_from), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_MINUTE_LAST},
    {.name = "night_to", .scalar = EV_U16, .offset = offsetof(notice_habits, night_to), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_MINUTE_LAST},
    {.name = "send_at", .scalar = EV_U16, .offset = offsetof(notice_habits, send_at), .count = NOTICE_SEND_TIMES,
     .bounded = true, .low = 0, .high = NOTICE_MINUTE_LAST},
    {.name = "report_at", .scalar = EV_U16, .offset = offsetof(notice_habits, report_at), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_MINUTE_LAST},
    {.name = "sounds", .scalar = EV_U8, .offset = offsetof(notice_habits, sounds), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_habits, spare), .count = 7,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_repaired_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_repaired, person), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(notice_repaired, kind), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "way", .scalar = EV_U8, .offset = offsetof(notice_repaired, way), .count = 1,
     .bounded = true, .low = NOTICE_WAY_OWN, .high = NOTICE_WAY_LEAD},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(notice_repaired, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "act", .scalar = EV_U64, .offset = offsetof(notice_repaired, act), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
};

static const ev_field notice_kept_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(notice_kept, number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "since_s", .scalar = EV_U32, .offset = offsetof(notice_kept, since_s), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "change", .scalar = EV_U16, .offset = offsetof(notice_kept, change), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "level", .scalar = EV_U8, .offset = offsetof(notice_kept, level), .count = 1,
     .bounded = true, .low = NOTICE_NOW, .high = NOTICE_NEWS},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(notice_kept, step), .count = 1,
     .bounded = true, .low = NOTICE_STEP_AGENT, .high = NOTICE_STEP_PERSON},
    {.name = "raise.subject", .scalar = EV_U8, .offset = offsetof(notice_kept, raise.subject), .count = NOTICE_SUBJECT_BYTES},
    {.name = "raise.source", .scalar = EV_U64, .offset = offsetof(notice_kept, raise.source), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "raise.opens_number", .scalar = EV_U64, .offset = offsetof(notice_kept, raise.opens_number), .count = 1},
    {.name = "raise.person", .scalar = EV_U32, .offset = offsetof(notice_kept, raise.person), .count = 1},
    {.name = "raise.place", .scalar = EV_U32, .offset = offsetof(notice_kept, raise.place), .count = 1},
    {.name = "raise.until_s", .scalar = EV_U32, .offset = offsetof(notice_kept, raise.until_s), .count = 1},
    {.name = "raise.holds_up", .scalar = EV_U32, .offset = offsetof(notice_kept, raise.holds_up), .count = 1},
    {.name = "raise.project", .scalar = EV_U32, .offset = offsetof(notice_kept, raise.project), .count = 1},
    {.name = "raise.text_person", .scalar = EV_U32, .offset = offsetof(notice_kept, raise.text_person), .count = 1},
    {.name = "raise.kind", .scalar = EV_U16, .offset = offsetof(notice_kept, raise.kind), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "raise.title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notice_kept, raise.title_bytes), .count = 1,
     .bounded = true, .low = 1, .high = NOTICE_TITLE_HELD_MOST},
    {.name = "raise.words_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notice_kept, raise.words_bytes), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_WORDS_HELD_MOST},
    {.name = "raise.choices_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notice_kept, raise.choices_bytes), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_CHOICES_BYTES_MOST},
    {.name = "raise.source_system", .scalar = EV_U8, .offset = offsetof(notice_kept, raise.source_system), .count = 1,
     .bounded = true, .low = 1, .high = NOTICE_SYSTEM_MOST},
    {.name = "raise.opens", .scalar = EV_U8, .offset = offsetof(notice_kept, raise.opens), .count = 1},
    {.name = "raise.facts", .scalar = EV_U8, .offset = offsetof(notice_kept, raise.facts), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_FACTS_ALL},
    {.name = "raise.choices", .scalar = EV_U8, .offset = offsetof(notice_kept, raise.choices), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_CHOICES_MOST},
    {.name = "raise.proposal", .scalar = EV_U8, .offset = offsetof(notice_kept, raise.proposal), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_CHOICES_MOST},
    {.name = "raise.can_undo", .scalar = EV_U8, .offset = offsetof(notice_kept, raise.can_undo), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "raise.text_seal", .scalar = EV_U8, .offset = offsetof(notice_kept, raise.text_seal), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "raise.state", .scalar = EV_U8, .offset = offsetof(notice_kept, raise.state), .count = 1,
     .bounded = true, .low = NOTICE_STATE_NOT_KNOWN, .high = NOTICE_STATE_COPY},
    {.name = "raise.words_seal", .scalar = EV_U8, .offset = offsetof(notice_kept, raise.words_seal), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "raise.spare_bytes", .scalar = EV_U8, .offset = offsetof(notice_kept, raise.spare_bytes), .count = 3,
     .bounded = true, .low = 0, .high = 0},
    {.name = "raise.spare", .scalar = EV_U32, .offset = offsetof(notice_kept, raise.spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_closed_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(notice_closed, number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "source", .scalar = EV_U64, .offset = offsetof(notice_closed, source), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_closed, person), .count = 1},
    {.name = "source_system", .scalar = EV_U8, .offset = offsetof(notice_closed, source_system), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_SYSTEM_MOST},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(notice_closed, how), .count = 1,
     .bounded = true, .low = NOTICE_HOW_OVER, .high = NOTICE_HOW_OLD},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_closed, spare), .count = 2,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_refused_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(notice_refused, subject), .count = NOTICE_SUBJECT_BYTES},
    {.name = "number", .scalar = EV_U64, .offset = offsetof(notice_refused, number), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(notice_refused, kind), .count = 1},
    {.name = "change", .scalar = EV_U16, .offset = offsetof(notice_refused, change), .count = 1},
    {.name = "request", .scalar = EV_U8, .offset = offsetof(notice_refused, request), .count = 1,
     .bounded = true, .low = NOTICE_REQUEST_RAISE, .high = NOTICE_REQUEST_MISTAKEN},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(notice_refused, reason), .count = 1,
     .bounded = true, .low = NOTICE_REASON_KIND, .high = NOTICE_REASON_FIELDS},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_refused, spare), .count = 2,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_answered_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(notice_answered, number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(notice_answered, subject), .count = NOTICE_SUBJECT_BYTES},
    {.name = "source", .scalar = EV_U64, .offset = offsetof(notice_answered, source), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "opens_number", .scalar = EV_U64, .offset = offsetof(notice_answered, opens_number), .count = 1},
    {.name = "act", .scalar = EV_U64, .offset = offsetof(notice_answered, act), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_answered, person), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(notice_answered, kind), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "change", .scalar = EV_U16, .offset = offsetof(notice_answered, change), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(notice_answered, note_bytes), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_NOTE_HELD_MOST},
    {.name = "source_system", .scalar = EV_U8, .offset = offsetof(notice_answered, source_system), .count = 1,
     .bounded = true, .low = 1, .high = NOTICE_SYSTEM_MOST},
    {.name = "opens", .scalar = EV_U8, .offset = offsetof(notice_answered, opens), .count = 1},
    {.name = "choice", .scalar = EV_U8, .offset = offsetof(notice_answered, choice), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_CHOICES_MOST},
    {.name = "way", .scalar = EV_U8, .offset = offsetof(notice_answered, way), .count = 1,
     .bounded = true, .low = NOTICE_WAY_OWN, .high = NOTICE_WAY_SILENCE},
    {.name = "text_seal", .scalar = EV_U8, .offset = offsetof(notice_answered, text_seal), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_answered, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_look_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(notice_look, number), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_look, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "sign", .scalar = EV_U8, .offset = offsetof(notice_look, sign), .count = 1,
     .bounded = true, .low = NOTICE_LOOK_BEGINS, .high = NOTICE_LOOK_ENDS},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(notice_look, what), .count = 1,
     .bounded = true, .low = NOTICE_LOOK_ENTRY, .high = NOTICE_LOOK_REPORT},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_look, spare), .count = 2,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_handed_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(notice_handed, number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "to_whom", .scalar = EV_U64, .offset = offsetof(notice_handed, to_whom), .count = 1},
    {.name = "until_s", .scalar = EV_U32, .offset = offsetof(notice_handed, until_s), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(notice_handed, kind), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "change", .scalar = EV_U16, .offset = offsetof(notice_handed, change), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(notice_handed, step), .count = 1,
     .bounded = true, .low = NOTICE_STEP_AGENT, .high = NOTICE_STEP_PERSON},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_handed, spare), .count = 7,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_mistaken_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(notice_mistaken, number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_mistaken, person), .count = 1},
    {.name = "change", .scalar = EV_U16, .offset = offsetof(notice_mistaken, change), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_mistaken, spare), .count = 2,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_send_wanted_fields[] = {
    {.name = "message", .scalar = EV_U64, .offset = offsetof(notice_send_wanted, message), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_send_wanted, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "count", .scalar = EV_U32, .offset = offsetof(notice_send_wanted, count), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "level", .scalar = EV_U8, .offset = offsetof(notice_send_wanted, level), .count = 1,
     .bounded = true, .low = NOTICE_NOW, .high = NOTICE_NEWS},
    {.name = "sound", .scalar = EV_U8, .offset = offsetof(notice_send_wanted, sound), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_send_wanted, spare), .count = 6,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_sent_fields[] = {
    {.name = "message", .scalar = EV_U64, .offset = offsetof(notice_sent, message), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_sent, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "count", .scalar = EV_U32, .offset = offsetof(notice_sent, count), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(notice_sent, result), .count = 1,
     .bounded = true, .low = NOTICE_SENT_ARRIVED, .high = NOTICE_SENT_UNSURE},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_sent, spare), .count = 7,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_figures_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(notice_figures, number), .count = 1},
    {.name = "had", .scalar = EV_U64, .offset = offsetof(notice_figures, had), .count = 1},
    {.name = "used", .scalar = EV_U64, .offset = offsetof(notice_figures, used), .count = 1},
    {.name = "goal", .scalar = EV_U64, .offset = offsetof(notice_figures, goal), .count = 1},
    {.name = "day", .scalar = EV_U32, .offset = offsetof(notice_figures, day), .count = 1},
    {.name = "missing_minutes", .scalar = EV_U16, .offset = offsetof(notice_figures, missing_minutes), .count = 1},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(notice_figures, what), .count = 1,
     .bounded = true, .low = NOTICE_OF_MACHINE, .high = NOTICE_OF_ACCOUNT},
    {.name = "unit", .scalar = EV_U8, .offset = offsetof(notice_figures, unit), .count = 1,
     .bounded = true, .low = NOTICE_IN_THOUSANDTHS, .high = NOTICE_IN_TOKENS},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_figures, spare), .count = 8,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_report_row_fields[] = {
    {.name = "entry", .scalar = EV_U32, .offset = offsetof(notice_report_row, entry), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "change", .scalar = EV_U16, .offset = offsetof(notice_report_row, change), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "section", .scalar = EV_U8, .offset = offsetof(notice_report_row, section), .count = 1,
     .bounded = true, .low = NOTICE_SECTION_NEEDS_YOU, .high = NOTICE_SECTION_PLAN},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_report_row, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_report_made_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_report_made, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "from_s", .scalar = EV_U32, .offset = offsetof(notice_report_made, from_s), .count = 1},
    {.name = "until_s", .scalar = EV_U32, .offset = offsetof(notice_report_made, until_s), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(notice_report_made, count), .count = 1,
     .bounded = true, .low = 0, .high = NOTICE_REPORT_ROWS_MOST},
    {.name = "sort", .scalar = EV_U8, .offset = offsetof(notice_report_made, sort), .count = 1,
     .bounded = true, .low = NOTICE_REPORT_MORNING, .high = NOTICE_REPORT_AWAY},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_report_made, spare), .count = 2,
     .bounded = true, .low = 0, .high = 0},
    {.name = "section_counts", .scalar = EV_U16, .offset = offsetof(notice_report_made, section_counts), .count = NOTICE_SECTIONS},
};

static const ev_field notice_day_spent_fields[] = {
    {.name = "day", .scalar = EV_U32, .offset = offsetof(notice_day_spent, day), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_day_spent, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "seconds", .scalar = EV_U32, .offset = offsetof(notice_day_spent, seconds), .count = 1},
    {.name = "decisions", .scalar = EV_U32, .offset = offsetof(notice_day_spent, decisions), .count = 1},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_day_spent, spare), .count = 8,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field notice_kind_held_fields[] = {
    {.name = "day", .scalar = EV_U32, .offset = offsetof(notice_kind_held, day), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(notice_kind_held, person), .count = 1},
    {.name = "entries", .scalar = EV_U32, .offset = offsetof(notice_kind_held, entries), .count = 1},
    {.name = "false_alarms", .scalar = EV_U32, .offset = offsetof(notice_kind_held, false_alarms), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(notice_kind_held, kind), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "held", .scalar = EV_U8, .offset = offsetof(notice_kind_held, held), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "way", .scalar = EV_U8, .offset = offsetof(notice_kind_held, way), .count = 1,
     .bounded = true, .low = NOTICE_WAY_NONE, .high = NOTICE_WAY_LEAD},
    {.name = "spare", .scalar = EV_U8, .offset = offsetof(notice_kind_held, spare), .count = 4,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry notice_raise_entry = {
    .name = "notice.raise", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_raise),
    .fields = notice_raise_fields, .field_count = sizeof notice_raise_fields / sizeof notice_raise_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = NOTICE_TAIL_MOST};

const ev_entry notice_over_entry = {
    .name = "notice.over", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_over),
    .fields = notice_over_fields, .field_count = sizeof notice_over_fields / sizeof notice_over_fields[0]};

const ev_entry notice_answer_entry = {
    .name = "notice.answer", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_answer),
    .fields = notice_answer_fields, .field_count = sizeof notice_answer_fields / sizeof notice_answer_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = NOTICE_NOTE_HELD_MOST};

const ev_entry notice_later_entry = {
    .name = "notice.later", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_later),
    .fields = notice_later_fields, .field_count = sizeof notice_later_fields / sizeof notice_later_fields[0]};

const ev_entry notice_habits_entry = {
    .name = "notice.habits", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_habits),
    .fields = notice_habits_fields, .field_count = sizeof notice_habits_fields / sizeof notice_habits_fields[0]};

const ev_entry notice_repaired_entry = {
    .name = "notice.repaired", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_repaired),
    .fields = notice_repaired_fields, .field_count = sizeof notice_repaired_fields / sizeof notice_repaired_fields[0]};

const ev_entry notice_kept_entry = {
    .name = "notice.kept", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_kept),
    .fields = notice_kept_fields, .field_count = sizeof notice_kept_fields / sizeof notice_kept_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = NOTICE_TAIL_MOST};

const ev_entry notice_closed_entry = {
    .name = "notice.closed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_closed),
    .fields = notice_closed_fields, .field_count = sizeof notice_closed_fields / sizeof notice_closed_fields[0]};

const ev_entry notice_refused_entry = {
    .name = "notice.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_refused),
    .fields = notice_refused_fields, .field_count = sizeof notice_refused_fields / sizeof notice_refused_fields[0]};

const ev_entry notice_answered_entry = {
    .name = "notice.answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_answered),
    .fields = notice_answered_fields, .field_count = sizeof notice_answered_fields / sizeof notice_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = NOTICE_NOTE_HELD_MOST};

const ev_entry notice_look_entry = {
    .name = "notice.look", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_look),
    .fields = notice_look_fields, .field_count = sizeof notice_look_fields / sizeof notice_look_fields[0]};

const ev_entry notice_handed_entry = {
    .name = "notice.handed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_handed),
    .fields = notice_handed_fields, .field_count = sizeof notice_handed_fields / sizeof notice_handed_fields[0]};

const ev_entry notice_mistaken_entry = {
    .name = "notice.mistaken", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_mistaken),
    .fields = notice_mistaken_fields, .field_count = sizeof notice_mistaken_fields / sizeof notice_mistaken_fields[0]};

const ev_entry notice_send_wanted_entry = {
    .name = "notice.send_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_send_wanted),
    .fields = notice_send_wanted_fields, .field_count = sizeof notice_send_wanted_fields / sizeof notice_send_wanted_fields[0]};

const ev_entry notice_sent_entry = {
    .name = "notice.sent", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_sent),
    .fields = notice_sent_fields, .field_count = sizeof notice_sent_fields / sizeof notice_sent_fields[0]};

const ev_entry notice_figures_entry = {
    .name = "notice.figures", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_figures),
    .fields = notice_figures_fields, .field_count = sizeof notice_figures_fields / sizeof notice_figures_fields[0]};

const ev_entry notice_report_made_entry = {
    .name = "notice.report_made", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_report_made),
    .fields = notice_report_made_fields, .field_count = sizeof notice_report_made_fields / sizeof notice_report_made_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = NOTICE_REPORT_ROWS_MOST * sizeof(notice_report_row), .tail_record_bytes = sizeof(notice_report_row),
    .tail_fields = notice_report_row_fields, .tail_field_count = sizeof notice_report_row_fields / sizeof notice_report_row_fields[0]};

const ev_entry notice_day_spent_entry = {
    .name = "notice.day_spent", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_day_spent),
    .fields = notice_day_spent_fields, .field_count = sizeof notice_day_spent_fields / sizeof notice_day_spent_fields[0]};

const ev_entry notice_kind_held_entry = {
    .name = "notice.kind_held", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(notice_kind_held),
    .fields = notice_kind_held_fields, .field_count = sizeof notice_kind_held_fields / sizeof notice_kind_held_fields[0]};

static const ev_entry *const notice_entries[] = {
    &notice_raise_entry,
    &notice_over_entry,
    &notice_answer_entry,
    &notice_later_entry,
    &notice_habits_entry,
    &notice_repaired_entry,
    &notice_kept_entry,
    &notice_closed_entry,
    &notice_refused_entry,
    &notice_answered_entry,
    &notice_look_entry,
    &notice_handed_entry,
    &notice_mistaken_entry,
    &notice_send_wanted_entry,
    &notice_sent_entry,
    &notice_figures_entry,
    &notice_report_made_entry,
    &notice_day_spent_entry,
    &notice_kind_held_entry,
};

const ev_catalog notice_library = {
    .name = "notice",
    .scope = EV_SCOPE_LIBRARY,
    .entries = notice_entries,
    .entry_count = sizeof notice_entries / sizeof notice_entries[0],
};
