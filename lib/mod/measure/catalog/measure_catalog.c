#include "lib/mod/measure/catalog/measure_catalog.h"

static const ev_field measure_figure_fields[] = {
    {.name = "figure", .scalar = EV_I64, .offset = offsetof(measure_figure, figure), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
};

static const ev_field measure_source_fields[] = {
    {.name = "source", .scalar = EV_U32, .offset = offsetof(measure_source, source), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "machine", .scalar = EV_U32, .offset = offsetof(measure_source, machine), .count = 1},
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(measure_source, starts), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "clock_us", .scalar = EV_I64, .offset = offsetof(measure_source, clock_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "version", .scalar = EV_U8, .offset = offsetof(measure_source, version), .count = MEASURE_VERSION_BYTES},
    {.name = "label_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(measure_source, label_bytes), .count = 1,
     .bounded = true, .low = 1, .high = MEASURE_LABEL_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(measure_source, reserved), .count = 7},
};

static const ev_field measure_machine_fields[] = {
    {.name = "source", .scalar = EV_U32, .offset = offsetof(measure_machine, source), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "span_ms", .scalar = EV_U32, .offset = offsetof(measure_machine, span_ms), .count = 1},
    {.name = "known", .scalar = EV_U64, .offset = offsetof(measure_machine, known), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX >> (63 - MEASURE_FIGURES_MOST)},
    {.name = "seen", .scalar = EV_U32, .offset = offsetof(measure_machine, seen), .count = 1},
    {.name = "fold", .scalar = EV_U8, .offset = offsetof(measure_machine, fold), .count = 1,
     .bounded = true, .low = MEASURE_FOLD_ONE, .high = MEASURE_FOLD_MAX},
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(measure_machine, count), .count = 1,
     .bounded = true, .low = 0, .high = MEASURE_FIGURES_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(measure_machine, reserved), .count = 10},
};

static const ev_field measure_step_fields[] = {
    {.name = "source", .scalar = EV_U32, .offset = offsetof(measure_step, source), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(measure_step, system), .count = 1,
     .bounded = true, .low = 1, .high = EV_MAX_SYSTEMS},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(measure_step, kind), .count = 1},
    {.name = "seq", .scalar = EV_U64, .offset = offsetof(measure_step, seq), .count = 1},
    {.name = "begin_us", .scalar = EV_I64, .offset = offsetof(measure_step, begin_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "work_us", .scalar = EV_U64, .offset = offsetof(measure_step, work_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "wait_us", .scalar = EV_U64, .offset = offsetof(measure_step, wait_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "longest_us", .scalar = EV_U64, .offset = offsetof(measure_step, longest_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "steps", .scalar = EV_U32, .offset = offsetof(measure_step, steps), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "records", .scalar = EV_U32, .offset = offsetof(measure_step, records), .count = 1},
    {.name = "refused", .scalar = EV_U32, .offset = offsetof(measure_step, refused), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(measure_step, reserved), .count = 4},
};

static const ev_field measure_wire_fields[] = {
    {.name = "source", .scalar = EV_U32, .offset = offsetof(measure_wire, source), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "press_number", .scalar = EV_U32, .offset = offsetof(measure_wire, press_number), .count = 1},
    {.name = "press_session", .scalar = EV_U64, .offset = offsetof(measure_wire, press_session), .count = 1},
    {.name = "connection", .scalar = EV_U64, .offset = offsetof(measure_wire, connection), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "line", .scalar = EV_U64, .offset = offsetof(measure_wire, line), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "at_us", .scalar = EV_I64, .offset = offsetof(measure_wire, at_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(measure_wire, system), .count = 1,
     .bounded = true, .low = 1, .high = EV_MAX_SYSTEMS},
    {.name = "way", .scalar = EV_U8, .offset = offsetof(measure_wire, way), .count = 1,
     .bounded = true, .low = MEASURE_RECEIVED, .high = MEASURE_SENT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(measure_wire, reserved), .count = 13},
};

static const ev_field measure_tap_fields[] = {
    {.name = "source", .scalar = EV_U32, .offset = offsetof(measure_tap, source), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "press_number", .scalar = EV_U32, .offset = offsetof(measure_tap, press_number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "press_session", .scalar = EV_U64, .offset = offsetof(measure_tap, press_session), .count = 1},
    {.name = "reacted_us", .scalar = EV_I64, .offset = offsetof(measure_tap, reacted_us), .count = 1,
     .bounded = true, .low = MEASURE_NOT_HAPPENED, .high = MEASURE_TAP_MOST_US},
    {.name = "sent_us", .scalar = EV_I64, .offset = offsetof(measure_tap, sent_us), .count = 1,
     .bounded = true, .low = MEASURE_NOT_HAPPENED, .high = MEASURE_TAP_MOST_US},
    {.name = "answered_us", .scalar = EV_I64, .offset = offsetof(measure_tap, answered_us), .count = 1,
     .bounded = true, .low = MEASURE_NOT_HAPPENED, .high = MEASURE_TAP_MOST_US},
    {.name = "drawn_us", .scalar = EV_I64, .offset = offsetof(measure_tap, drawn_us), .count = 1,
     .bounded = true, .low = MEASURE_NOT_HAPPENED, .high = MEASURE_TAP_MOST_US},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(measure_tap, result), .count = 1,
     .bounded = true, .low = MEASURE_ANSWERED, .high = MEASURE_NOTHING_SENT},
    {.name = "screen_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(measure_tap, screen_bytes), .count = 1,
     .bounded = true, .low = 1, .high = MEASURE_SCREEN_MOST},
    {.name = "element_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(measure_tap, element_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MEASURE_ELEMENT_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(measure_tap, reserved), .count = 21},
};

static const ev_field measure_visit_fields[] = {
    {.name = "source", .scalar = EV_U32, .offset = offsetof(measure_visit, source), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "phase", .scalar = EV_U8, .offset = offsetof(measure_visit, phase), .count = 1,
     .bounded = true, .low = MEASURE_BEGINS, .high = MEASURE_ENDS},
    {.name = "role", .scalar = EV_U8, .offset = offsetof(measure_visit, role), .count = 1},
    {.name = "platform", .scalar = EV_U8, .offset = offsetof(measure_visit, platform), .count = 1,
     .bounded = true, .low = MEASURE_PLATFORM_OTHER, .high = MEASURE_PLATFORM_WINDOWS},
    {.name = "browser", .scalar = EV_U8, .offset = offsetof(measure_visit, browser), .count = 1,
     .bounded = true, .low = MEASURE_BROWSER_OTHER, .high = MEASURE_BROWSER_NONE},
    {.name = "visit", .scalar = EV_U64, .offset = offsetof(measure_visit, visit), .count = 1},
    {.name = "mark", .scalar = EV_U64, .offset = offsetof(measure_visit, mark), .count = 1},
    {.name = "length_s", .scalar = EV_U32, .offset = offsetof(measure_visit, length_s), .count = 1,
     .bounded = true, .low = 0, .high = MEASURE_VISIT_MOST_S},
    {.name = "browser_version", .scalar = EV_U16, .offset = offsetof(measure_visit, browser_version), .count = 1},
    {.name = "width_tens", .scalar = EV_U16, .offset = offsetof(measure_visit, width_tens), .count = 1},
    {.name = "height_tens", .scalar = EV_U16, .offset = offsetof(measure_visit, height_tens), .count = 1},
    {.name = "brand_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(measure_visit, brand_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MEASURE_BRAND_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(measure_visit, reserved), .count = 13},
};

static const ev_field measure_seen_fields[] = {
    {.name = "source", .scalar = EV_U32, .offset = offsetof(measure_seen, source), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "place", .scalar = EV_U32, .offset = offsetof(measure_seen, place), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "visit", .scalar = EV_U64, .offset = offsetof(measure_seen, visit), .count = 1},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(measure_seen, what), .count = 1,
     .bounded = true, .low = MEASURE_VISIBLE, .high = MEASURE_USED},
    {.name = "screen_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(measure_seen, screen_bytes), .count = 1,
     .bounded = true, .low = 1, .high = MEASURE_SCREEN_MOST},
    {.name = "element_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(measure_seen, element_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MEASURE_ELEMENT_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(measure_seen, reserved), .count = 13},
};

static const ev_field measure_trouble_fields[] = {
    {.name = "source", .scalar = EV_U32, .offset = offsetof(measure_trouble, source), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "place", .scalar = EV_U32, .offset = offsetof(measure_trouble, place), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "visit", .scalar = EV_U64, .offset = offsetof(measure_trouble, visit), .count = 1},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(measure_trouble, what), .count = 1,
     .bounded = true, .low = MEASURE_TAP_ON_NOTHING, .high = MEASURE_FORM_LEFT},
    {.name = "screen_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(measure_trouble, screen_bytes), .count = 1,
     .bounded = true, .low = 1, .high = MEASURE_SCREEN_MOST},
    {.name = "element_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(measure_trouble, element_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MEASURE_ELEMENT_MOST},
    {.name = "touched", .scalar = EV_U8, .offset = offsetof(measure_trouble, touched), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(measure_trouble, reserved), .count = 12},
};

static const ev_field measure_count_fields[] = {
    {.name = "source", .scalar = EV_U32, .offset = offsetof(measure_count, source), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "span_ms", .scalar = EV_U32, .offset = offsetof(measure_count, span_ms), .count = 1},
    {.name = "cases", .scalar = EV_U64, .offset = offsetof(measure_count, cases), .count = 1},
    {.name = "total", .scalar = EV_U64, .offset = offsetof(measure_count, total), .count = 1},
    {.name = "name_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(measure_count, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = MEASURE_NAME_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(measure_count, reserved), .count = 7},
};

static const ev_field measure_lost_fields[] = {
    {.name = "source", .scalar = EV_U32, .offset = offsetof(measure_lost, source), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "stage", .scalar = EV_U8, .offset = offsetof(measure_lost, stage), .count = 1,
     .bounded = true, .low = MEASURE_LOST_BY_SENDER, .high = MEASURE_LOST_BY_FILE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(measure_lost, reserved), .count = 3},
    {.name = "dropped", .scalar = EV_U64, .offset = offsetof(measure_lost, dropped), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "total", .scalar = EV_U64, .offset = offsetof(measure_lost, total), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
};

static const ev_field measure_closed_fields[] = {
    {.name = "source", .scalar = EV_U32, .offset = offsetof(measure_closed, source), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(measure_closed, reserved), .count = 4},
    {.name = "records", .scalar = EV_U64, .offset = offsetof(measure_closed, records), .count = 1},
};

const ev_entry measure_source_entry = {
    .name = "measure.source", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(measure_source),
    .fields = measure_source_fields, .field_count = sizeof measure_source_fields / sizeof measure_source_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MEASURE_LABEL_MOST};

const ev_entry measure_machine_entry = {
    .name = "measure.machine", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(measure_machine),
    .fields = measure_machine_fields, .field_count = sizeof measure_machine_fields / sizeof measure_machine_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = MEASURE_FIGURES_MOST * sizeof(measure_figure), .tail_record_bytes = sizeof(measure_figure),
    .tail_fields = measure_figure_fields, .tail_field_count = sizeof measure_figure_fields / sizeof measure_figure_fields[0]};

const ev_entry measure_step_entry = {
    .name = "measure.step", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(measure_step),
    .fields = measure_step_fields, .field_count = sizeof measure_step_fields / sizeof measure_step_fields[0]};

const ev_entry measure_wire_entry = {
    .name = "measure.wire", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(measure_wire),
    .fields = measure_wire_fields, .field_count = sizeof measure_wire_fields / sizeof measure_wire_fields[0]};

const ev_entry measure_tap_entry = {
    .name = "measure.tap", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(measure_tap),
    .fields = measure_tap_fields, .field_count = sizeof measure_tap_fields / sizeof measure_tap_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MEASURE_SCREEN_MOST + MEASURE_ELEMENT_MOST};

const ev_entry measure_visit_entry = {
    .name = "measure.visit", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(measure_visit),
    .fields = measure_visit_fields, .field_count = sizeof measure_visit_fields / sizeof measure_visit_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MEASURE_BRAND_MOST};

const ev_entry measure_seen_entry = {
    .name = "measure.seen", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(measure_seen),
    .fields = measure_seen_fields, .field_count = sizeof measure_seen_fields / sizeof measure_seen_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MEASURE_SCREEN_MOST + MEASURE_ELEMENT_MOST};

const ev_entry measure_trouble_entry = {
    .name = "measure.trouble", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(measure_trouble),
    .fields = measure_trouble_fields, .field_count = sizeof measure_trouble_fields / sizeof measure_trouble_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MEASURE_SCREEN_MOST + MEASURE_ELEMENT_MOST};

const ev_entry measure_count_entry = {
    .name = "measure.count", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(measure_count),
    .fields = measure_count_fields, .field_count = sizeof measure_count_fields / sizeof measure_count_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MEASURE_NAME_MOST};

const ev_entry measure_lost_entry = {
    .name = "measure.lost", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(measure_lost),
    .fields = measure_lost_fields, .field_count = sizeof measure_lost_fields / sizeof measure_lost_fields[0]};

const ev_entry measure_closed_entry = {
    .name = "measure.closed", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(measure_closed),
    .fields = measure_closed_fields, .field_count = sizeof measure_closed_fields / sizeof measure_closed_fields[0]};

static const ev_entry *const measure_entries[] = {
    &measure_source_entry,
    &measure_machine_entry,
    &measure_step_entry,
    &measure_wire_entry,
    &measure_tap_entry,
    &measure_visit_entry,
    &measure_seen_entry,
    &measure_trouble_entry,
    &measure_count_entry,
    &measure_lost_entry,
    &measure_closed_entry,
};

const ev_catalog measure_library = {
    .name = "measure",
    .scope = EV_SCOPE_LIBRARY,
    .entries = measure_entries,
    .entry_count = sizeof measure_entries / sizeof measure_entries[0],
};
