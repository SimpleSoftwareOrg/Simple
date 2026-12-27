#include "lib/mod/relbook/catalog/relbook_catalog.h"

static const ev_field ordered_fields[] = {
    {.name = "release", .scalar = EV_U64, .offset = offsetof(release_ordered, release), .count = 1},
    {.name = "approval", .scalar = EV_U64, .offset = offsetof(release_ordered, approval), .count = 1},
    {.name = "piece", .scalar = EV_U8, .offset = offsetof(release_ordered, piece), .count = RELEASE_PIECE_BYTES},
    {.name = "old_digest", .scalar = EV_U8, .offset = offsetof(release_ordered, old_digest), .count = RELEASE_DIGEST_BYTES},
    {.name = "new_digest", .scalar = EV_U8, .offset = offsetof(release_ordered, new_digest), .count = RELEASE_DIGEST_BYTES},
    {.name = "mark", .scalar = EV_U8, .offset = offsetof(release_ordered, mark), .count = RELEASE_MARK_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(release_ordered, person), .count = 1},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(release_ordered, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = RELEASE_NAME_MOST},
    {.name = "plan_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(release_ordered, plan_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RELEASE_PLAN_MOST},
    {.name = "declaration_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(release_ordered, declaration_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RELEASE_DECLARATION_MOST},
    {.name = "replay", .scalar = EV_U8, .offset = offsetof(release_ordered, replay), .count = 1,
     .bounded = true, .low = RELEASE_GREEN, .high = RELEASE_NOT_PROVEN},
    {.name = "way", .scalar = EV_U8, .offset = offsetof(release_ordered, way), .count = 1,
     .bounded = true, .low = RELEASE_AS_FILE, .high = RELEASE_AS_WHOLE},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_ordered, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(release_ordered, commit), .count = RELEASE_COMMIT_BYTES},
    {.name = "approved_by", .scalar = EV_U32, .offset = offsetof(release_ordered, approved_by), .count = 1},
    {.name = "approval_what", .scalar = EV_U8, .offset = offsetof(release_ordered, approval_what), .count = 1,
     .bounded = true, .low = RELEASE_NO_YES, .high = RELEASE_PRESS},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(release_ordered, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(release_ordered, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_number", .scalar = EV_U64, .offset = offsetof(release_ordered, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field person_found_fields[] = {
    {.name = "release", .scalar = EV_U64, .offset = offsetof(release_person_found, release), .count = 1},
    {.name = "customer", .scalar = EV_U64, .offset = offsetof(release_person_found, customer), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_person_found, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(release_person_found, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field copy_ready_fields[] = {
    {.name = "release", .scalar = EV_U64, .offset = offsetof(release_copy_ready, release), .count = 1},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(release_copy_ready, until_us), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_copy_ready, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(release_copy_ready, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field moved_fields[] = {
    {.name = "release", .scalar = EV_U64, .offset = offsetof(release_moved, release), .count = 1},
    {.name = "share", .scalar = EV_U32, .offset = offsetof(release_moved, share), .count = 1,
     .bounded = true, .low = 0, .high = RELEASE_WHOLE},
    {.name = "value", .scalar = EV_U32, .offset = offsetof(release_moved, value), .count = 1},
    {.name = "step", .scalar = EV_U16, .offset = offsetof(release_moved, step), .count = 1,
     .bounded = true, .low = 1, .high = RELEASE_STEPS_MOST},
    {.name = "stage", .scalar = EV_U8, .offset = offsetof(release_moved, stage), .count = 1,
     .bounded = true, .low = RELEASE_SHADOW, .high = RELEASE_ATTACHED},
    {.name = "by_whom", .scalar = EV_U8, .offset = offsetof(release_moved, by_whom), .count = 1,
     .bounded = true, .low = RELEASE_BY_PLAN, .high = RELEASE_BY_PERSON},
    {.name = "property", .scalar = EV_U8, .offset = offsetof(release_moved, property), .count = 1,
     .bounded = true, .low = 0, .high = RELEASE_PROPERTY_LAST},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(release_moved, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(release_moved, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_moved, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(release_moved, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field yes_wanted_fields[] = {
    {.name = "release", .scalar = EV_U64, .offset = offsetof(release_yes_wanted, release), .count = 1},
    {.name = "step", .scalar = EV_U16, .offset = offsetof(release_yes_wanted, step), .count = 1,
     .bounded = true, .low = 1, .high = RELEASE_STEPS_MOST},
    {.name = "reach", .scalar = EV_U8, .offset = offsetof(release_yes_wanted, reach), .count = 1,
     .bounded = true, .low = RELEASE_REACH_NOBODY, .high = RELEASE_REACH_ALL},
    {.name = "now_at", .scalar = EV_U8, .offset = offsetof(release_yes_wanted, now_at), .count = 1,
     .bounded = true, .low = 0, .high = RELEASE_ATTACHED},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(release_yes_wanted, why), .count = 1,
     .bounded = true, .low = RELEASE_ALWAYS_WAITS, .high = RELEASE_BASE_CHANGED},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(release_yes_wanted, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(release_yes_wanted, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_yes_wanted, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "round", .scalar = EV_U32, .offset = offsetof(release_yes_wanted, round), .count = 1},
    {.name = "spare_number", .scalar = EV_U64, .offset = offsetof(release_yes_wanted, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field agreed_fields[] = {
    {.name = "release", .scalar = EV_U64, .offset = offsetof(release_agreed, release), .count = 1},
    {.name = "number", .scalar = EV_U64, .offset = offsetof(release_agreed, number), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(release_agreed, person), .count = 1},
    {.name = "step", .scalar = EV_U16, .offset = offsetof(release_agreed, step), .count = 1,
     .bounded = true, .low = 1, .high = RELEASE_STEPS_MOST},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(release_agreed, what), .count = 1,
     .bounded = true, .low = RELEASE_QUESTION, .high = RELEASE_PRESS},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(release_agreed, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_agreed, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "round", .scalar = EV_U32, .offset = offsetof(release_agreed, round), .count = 1},
    {.name = "spare_number", .scalar = EV_U64, .offset = offsetof(release_agreed, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field stop_asked_fields[] = {
    {.name = "release", .scalar = EV_U64, .offset = offsetof(release_stop_asked, release), .count = 1},
    {.name = "question", .scalar = EV_U64, .offset = offsetof(release_stop_asked, question), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(release_stop_asked, person), .count = 1},
    {.name = "from_whom", .scalar = EV_U8, .offset = offsetof(release_stop_asked, from_whom), .count = 1,
     .bounded = true, .low = RELEASE_FROM_PERSON, .high = RELEASE_FROM_FACTORY},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(release_stop_asked, why), .count = 1,
     .bounded = true, .low = RELEASE_STOP, .high = RELEASE_SEND_BACK},
    {.name = "question_what", .scalar = EV_U8, .offset = offsetof(release_stop_asked, question_what), .count = 1,
     .bounded = true, .low = RELEASE_NO_YES, .high = RELEASE_PRESS},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(release_stop_asked, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_stop_asked, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(release_stop_asked, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field differed_fields[] = {
    {.name = "release", .scalar = EV_U64, .offset = offsetof(release_differed, release), .count = 1},
    {.name = "sequence", .scalar = EV_U64, .offset = offsetof(release_differed, sequence), .count = 1},
    {.name = "before", .scalar = EV_U64, .offset = offsetof(release_differed, before), .count = 1},
    {.name = "after", .scalar = EV_U64, .offset = offsetof(release_differed, after), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(release_differed, kind), .count = 1},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(release_differed, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "field", .scalar = EV_U32, .offset = offsetof(release_differed, field), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_differed, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(release_differed, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field stopped_fields[] = {
    {.name = "release", .scalar = EV_U64, .offset = offsetof(release_stopped, release), .count = 1},
    {.name = "value", .scalar = EV_U64, .offset = offsetof(release_stopped, value), .count = 1},
    {.name = "limit", .scalar = EV_U64, .offset = offsetof(release_stopped, limit), .count = 1},
    {.name = "sequence", .scalar = EV_U64, .offset = offsetof(release_stopped, sequence), .count = 1},
    {.name = "wrong_given", .scalar = EV_U64, .offset = offsetof(release_stopped, wrong_given), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(release_stopped, kind), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(release_stopped, reason), .count = 1,
     .bounded = true, .low = RELEASE_BY_DIFFERENCE, .high = RELEASE_BY_REQUEST},
    {.name = "stage", .scalar = EV_U8, .offset = offsetof(release_stopped, stage), .count = 1,
     .bounded = true, .low = 0, .high = RELEASE_ATTACHED},
    {.name = "spare_figure", .scalar = EV_U16, .offset = offsetof(release_stopped, spare_figure), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_system", .scalar = EV_U16, .offset = offsetof(release_stopped, spare_system), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_stopped, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(release_stopped, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field ended_fields[] = {
    {.name = "release", .scalar = EV_U64, .offset = offsetof(release_ended, release), .count = 1},
    {.name = "compared", .scalar = EV_U64, .offset = offsetof(release_ended, compared), .count = 1},
    {.name = "wanted", .scalar = EV_U64, .offset = offsetof(release_ended, wanted), .count = 1},
    {.name = "wrong", .scalar = EV_U64, .offset = offsetof(release_ended, wrong), .count = 1},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(release_ended, line), .count = 1},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(release_ended, result), .count = 1,
     .bounded = true, .low = RELEASE_LIVE, .high = RELEASE_NOT_STOPPED},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(release_ended, reason), .count = 1},
    {.name = "reasons_of", .scalar = EV_U8, .offset = offsetof(release_ended, reasons_of), .count = 1,
     .bounded = true, .low = RELEASE_REASON_OWN, .high = RELEASE_REASON_DECLARATION},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(release_ended, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_ended, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(release_ended, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field frozen_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(release_frozen, person), .count = 1},
    {.name = "is_on", .scalar = EV_U8, .offset = offsetof(release_frozen, is_on), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(release_frozen, reason), .count = 1,
     .bounded = true, .low = RELEASE_FROZEN_BY_PERSON, .high = RELEASE_FROZEN_BY_TEST},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(release_frozen, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_frozen, project), .count = 1},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(release_frozen, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field figures_wanted_fields[] = {
    {.name = "release", .scalar = EV_U64, .offset = offsetof(release_figures_wanted, release), .count = 1},
    {.name = "answers", .scalar = EV_U32, .offset = offsetof(release_figures_wanted, answers), .count = 1},
    {.name = "step", .scalar = EV_U16, .offset = offsetof(release_figures_wanted, step), .count = 1,
     .bounded = true, .low = 0, .high = RELEASE_STEPS_MOST},
    {.name = "judge", .scalar = EV_U8, .offset = offsetof(release_figures_wanted, judge), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "named", .scalar = EV_U8, .offset = offsetof(release_figures_wanted, named), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_figures_wanted, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "round", .scalar = EV_U32, .offset = offsetof(release_figures_wanted, round), .count = 1},
    {.name = "spare_number", .scalar = EV_U64, .offset = offsetof(release_figures_wanted, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field figures_fields[] = {
    {.name = "release", .scalar = EV_U64, .offset = offsetof(release_figures, release), .count = 1},
    {.name = "compared", .scalar = EV_U64, .offset = offsetof(release_figures, compared), .count = 1},
    {.name = "wanted", .scalar = EV_U64, .offset = offsetof(release_figures, wanted), .count = 1},
    {.name = "wrong", .scalar = EV_U64, .offset = offsetof(release_figures, wrong), .count = 1},
    {.name = "due", .scalar = EV_U64, .offset = offsetof(release_figures, due), .count = 1},
    {.name = "shown", .scalar = EV_U64, .offset = offsetof(release_figures, shown), .count = 1},
    {.name = "step", .scalar = EV_U16, .offset = offsetof(release_figures, step), .count = 1,
     .bounded = true, .low = 0, .high = RELEASE_STEPS_MOST},
    {.name = "ready", .scalar = EV_U8, .offset = offsetof(release_figures, ready), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "judged", .scalar = EV_U8, .offset = offsetof(release_figures, judged), .count = 1,
     .bounded = true, .low = RELEASE_NOT_JUDGED, .high = RELEASE_JUDGED_WORSE},
    {.name = "named", .scalar = EV_U8, .offset = offsetof(release_figures, named), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(release_figures, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(release_figures, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "figure", .scalar = EV_CHAR, .offset = offsetof(release_figures, figure), .count = RELEASE_FIGURE_BYTES},
    {.name = "before_cases", .scalar = EV_U32, .offset = offsetof(release_figures, before_cases), .count = 1},
    {.name = "before_total", .scalar = EV_U32, .offset = offsetof(release_figures, before_total), .count = 1},
    {.name = "now_cases", .scalar = EV_U32, .offset = offsetof(release_figures, now_cases), .count = 1},
    {.name = "now_total", .scalar = EV_U32, .offset = offsetof(release_figures, now_total), .count = 1},
    {.name = "counted", .scalar = EV_U32, .offset = offsetof(release_figures, counted), .count = 1},
    {.name = "needed", .scalar = EV_U32, .offset = offsetof(release_figures, needed), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_figures, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "round", .scalar = EV_U32, .offset = offsetof(release_figures, round), .count = 1},
    {.name = "spare_number", .scalar = EV_U64, .offset = offsetof(release_figures, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field found_live_fields[] = {
    {.name = "project", .scalar = EV_U32, .offset = offsetof(release_found_live, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(release_found_live, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = RELEASE_NAME_MOST},
    {.name = "by_whom", .scalar = EV_U8, .offset = offsetof(release_found_live, by_whom), .count = 1,
     .bounded = true, .low = RELEASE_FOUND_FROM_RELEASE, .high = RELEASE_FOUND_NOT_KNOWN},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(release_found_live, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "journal_line", .scalar = EV_U64, .offset = offsetof(release_found_live, journal_line), .count = 1},
    {.name = "digest", .scalar = EV_U8, .offset = offsetof(release_found_live, digest), .count = RELEASE_DIGEST_BYTES},
    {.name = "before", .scalar = EV_U8, .offset = offsetof(release_found_live, before), .count = RELEASE_DIGEST_BYTES},
    {.name = "commit", .scalar = EV_U8, .offset = offsetof(release_found_live, commit), .count = RELEASE_COMMIT_BYTES},
    {.name = "spare_number", .scalar = EV_U64, .offset = offsetof(release_found_live, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry release_ordered_entry = {
    .name = "relbook.ordered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_ordered),
    .fields = ordered_fields, .field_count = sizeof ordered_fields / sizeof ordered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RELEASE_TEXT_MOST};

const ev_entry release_person_found_entry = {
    .name = "relbook.person_found", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_person_found),
    .fields = person_found_fields, .field_count = sizeof person_found_fields / sizeof person_found_fields[0]};

const ev_entry release_copy_ready_entry = {
    .name = "relbook.copy_ready", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_copy_ready),
    .fields = copy_ready_fields, .field_count = sizeof copy_ready_fields / sizeof copy_ready_fields[0]};

const ev_entry release_moved_entry = {
    .name = "relbook.moved", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_moved),
    .fields = moved_fields, .field_count = sizeof moved_fields / sizeof moved_fields[0]};

const ev_entry release_yes_wanted_entry = {
    .name = "relbook.yes_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_yes_wanted),
    .fields = yes_wanted_fields, .field_count = sizeof yes_wanted_fields / sizeof yes_wanted_fields[0]};

const ev_entry release_agreed_entry = {
    .name = "relbook.agreed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_agreed),
    .fields = agreed_fields, .field_count = sizeof agreed_fields / sizeof agreed_fields[0]};

const ev_entry release_stop_asked_entry = {
    .name = "relbook.stop_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_stop_asked),
    .fields = stop_asked_fields, .field_count = sizeof stop_asked_fields / sizeof stop_asked_fields[0]};

const ev_entry release_differed_entry = {
    .name = "relbook.differed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_differed),
    .fields = differed_fields, .field_count = sizeof differed_fields / sizeof differed_fields[0]};

const ev_entry release_stopped_entry = {
    .name = "relbook.stopped", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_stopped),
    .fields = stopped_fields, .field_count = sizeof stopped_fields / sizeof stopped_fields[0]};

const ev_entry release_ended_entry = {
    .name = "relbook.ended", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_ended),
    .fields = ended_fields, .field_count = sizeof ended_fields / sizeof ended_fields[0]};

const ev_entry release_frozen_entry = {
    .name = "relbook.frozen", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_frozen),
    .fields = frozen_fields, .field_count = sizeof frozen_fields / sizeof frozen_fields[0]};

const ev_entry release_figures_wanted_entry = {
    .name = "relbook.figures_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_figures_wanted),
    .fields = figures_wanted_fields, .field_count = sizeof figures_wanted_fields / sizeof figures_wanted_fields[0]};

const ev_entry release_figures_entry = {
    .name = "relbook.figures", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_figures),
    .fields = figures_fields, .field_count = sizeof figures_fields / sizeof figures_fields[0]};

const ev_entry release_found_live_entry = {
    .name = "relbook.found_live", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(release_found_live),
    .fields = found_live_fields, .field_count = sizeof found_live_fields / sizeof found_live_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RELEASE_NAME_MOST};

static const ev_entry *const release_entries[] = {
    &release_ordered_entry, &release_person_found_entry, &release_copy_ready_entry,
    &release_moved_entry, &release_yes_wanted_entry, &release_agreed_entry,
    &release_stop_asked_entry, &release_differed_entry, &release_stopped_entry,
    &release_ended_entry, &release_frozen_entry, &release_figures_wanted_entry,
    &release_figures_entry, &release_found_live_entry,
};

const ev_catalog release_library = {
    .name = "relbook",
    .scope = EV_SCOPE_LIBRARY,
    .entries = release_entries,
    .entry_count = sizeof release_entries / sizeof release_entries[0],
};
