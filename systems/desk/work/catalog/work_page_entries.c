#include "systems/desk/work/catalog/work_catalog.h"

#include "lib/mod/pageread/catalog/pageread_catalog.h"

static const ev_field work_page_step_fields[] = {
    {.name = "wait_ms", .scalar = EV_U32, .offset = offsetof(work_page_step, wait_ms), .count = 1,
     .bounded = true, .low = 0, .high = WORK_PAGE_WAIT_MAX_MS},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(work_page_step, kind), .count = 1,
     .bounded = true, .low = WORK_PAGE_STEP_OPEN, .high = WORK_PAGE_STEP_MAX},
    {.name = "screen", .scalar = EV_U8, .offset = offsetof(work_page_step, screen), .count = 1,
     .bounded = true, .low = 0, .high = WORK_PAGE_SCREENS_MAX - 1},
    {.name = "control", .scalar = EV_U8, .offset = offsetof(work_page_step, control), .count = 1,
     .bounded = true, .low = 0, .high = WORK_PAGE_CONTROLS_MAX - 1},
    {.name = "field", .scalar = EV_U8, .offset = offsetof(work_page_step, field), .count = 1,
     .bounded = true, .low = 0, .high = WORK_FIELD_MAX},
};

static const ev_field work_page_plan_loaded_fields[] = {
    {.name = "plan_hash", .scalar = EV_U8, .offset = offsetof(work_page_plan_loaded, plan_hash), .count = WORK_HASH_BYTES},
    {.name = "site_hash", .scalar = EV_U8, .offset = offsetof(work_page_plan_loaded, site_hash), .count = WORK_HASH_BYTES},
    {.name = "screen_controls", .scalar = EV_U8, .offset = offsetof(work_page_plan_loaded, screen_controls), .count = WORK_PAGE_SCREENS_MAX,
     .bounded = true, .low = 0, .high = WORK_PAGE_CONTROLS_MAX},
    {.name = "step_count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(work_page_plan_loaded, step_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_PAGE_STEPS_MAX},
    {.name = "screen_count", .scalar = EV_U8, .offset = offsetof(work_page_plan_loaded, screen_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_PAGE_SCREENS_MAX},
    {.name = "job", .scalar = EV_U8, .offset = offsetof(work_page_plan_loaded, job), .count = 1,
     .bounded = true, .low = WORK_PAGE_JOB_CREATE, .high = WORK_PAGE_JOB_MAX},
    {.name = "own_test", .scalar = EV_U8, .offset = offsetof(work_page_plan_loaded, own_test), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_page_plan_loaded, reserved), .count = 3},
};

static const ev_field work_page_run_started_fields[] = {
    {.name = "plan_hash", .scalar = EV_U8, .offset = offsetof(work_page_run_started, plan_hash), .count = WORK_HASH_BYTES},
    {.name = "site_hash", .scalar = EV_U8, .offset = offsetof(work_page_run_started, site_hash), .count = WORK_HASH_BYTES},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_page_run_started, run_id), .count = 1},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(work_page_run_started, site_id), .count = 1},
    {.name = "step_count", .scalar = EV_U16, .offset = offsetof(work_page_run_started, step_count), .count = 1,
     .bounded = true, .low = 1, .high = WORK_PAGE_STEPS_MAX},
};

static const ev_field work_page_moved_fields[] = {
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_page_moved, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_page_moved, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(work_page_moved, state), .count = 1,
     .bounded = true, .low = WORK_PAGE_STATE_IDLE, .high = WORK_PAGE_STATE_MOST},
    {.name = "part", .scalar = EV_U8, .offset = offsetof(work_page_moved, part), .count = 1,
     .bounded = true, .low = 0, .high = WORK_PAGE_PARTS_MAX - 1},
};

static const ev_field work_page_asked_fields[] = {
    {.name = "plan_hash", .scalar = EV_U8, .offset = offsetof(work_page_asked, plan_hash), .count = WORK_HASH_BYTES},
    {.name = "site_hash", .scalar = EV_U8, .offset = offsetof(work_page_asked, site_hash), .count = WORK_HASH_BYTES},
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(work_page_asked, request_num), .count = 1},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_page_asked, run_id), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_page_asked, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "question", .scalar = EV_U8, .offset = offsetof(work_page_asked, question), .count = 1,
     .bounded = true, .low = PAGEREAD_KIND_SCREEN, .high = PAGEREAD_KIND_CHECKED},
    {.name = "screen", .scalar = EV_U8, .offset = offsetof(work_page_asked, screen), .count = 1,
     .bounded = true, .low = 0, .high = WORK_PAGE_SCREENS_MAX - 1},
    {.name = "part", .scalar = EV_U8, .offset = offsetof(work_page_asked, part), .count = 1,
     .bounded = true, .low = 0, .high = WORK_PAGE_PARTS_MAX - 1},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(work_page_asked, state), .count = 1,
     .bounded = true, .low = WORK_PAGE_STATE_LOADING, .high = WORK_PAGE_STATE_MOST},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(work_page_asked, flags), .count = 1, .bounded = true, .low = 0, .high = WORK_PAGE_ASKED_FLAGS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_page_asked, reserved), .count = 1},
    {.name = "at_x", .scalar = EV_U16, .offset = offsetof(work_page_asked, at_x), .count = 1},
    {.name = "at_y", .scalar = EV_U16, .offset = offsetof(work_page_asked, at_y), .count = 1},
};

static const ev_field work_page_stopped_fields[] = {
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_page_stopped, run_id), .count = 1},
    {.name = "first_diff", .scalar = EV_U32, .offset = offsetof(work_page_stopped, first_diff), .count = 1},
    {.name = "step_index", .scalar = EV_U16, .offset = offsetof(work_page_stopped, step_index), .count = 1,
     .bounded = true, .low = 0, .high = WORK_STEP_INDEX_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(work_page_stopped, state), .count = 1,
     .bounded = true, .low = WORK_PAGE_STATE_IDLE, .high = WORK_PAGE_STATE_MOST},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(work_page_stopped, why), .count = 1,
     .bounded = true, .low = WORK_PAGE_WHY_ANSWER, .high = WORK_PAGE_WHY_MOST},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(work_page_stopped, outcome), .count = 1},
    {.name = "question", .scalar = EV_U8, .offset = offsetof(work_page_stopped, question), .count = 1,
     .bounded = true, .low = 0, .high = PAGEREAD_KIND_CHECKED},
    {.name = "screen", .scalar = EV_U8, .offset = offsetof(work_page_stopped, screen), .count = 1,
     .bounded = true, .low = 0, .high = WORK_PAGE_SCREENS_MAX - 1},
    {.name = "part", .scalar = EV_U8, .offset = offsetof(work_page_stopped, part), .count = 1,
     .bounded = true, .low = 0, .high = WORK_PAGE_PARTS_MAX - 1},
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(work_page_stopped, request_num), .count = 1},
};

static const ev_field work_site_looking_set_fields[] = {
    {.name = "site_key", .scalar = EV_U8, .offset = offsetof(work_site_looking_set, site_key), .count = WORK_HASH_BYTES},
    {.name = "site_hash", .scalar = EV_U8, .offset = offsetof(work_site_looking_set, site_hash), .count = WORK_HASH_BYTES},
    {.name = "changed_time_us", .scalar = EV_I64, .offset = offsetof(work_site_looking_set, changed_time_us), .count = 1},
    {.name = "person_id", .scalar = EV_U32, .offset = offsetof(work_site_looking_set, person_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "released", .scalar = EV_U8, .offset = offsetof(work_site_looking_set, released), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "sender", .scalar = EV_U8, .offset = offsetof(work_site_looking_set, sender), .count = 1,
     .bounded = true, .low = WORK_SENT_BY_HOST, .high = WORK_SENT_BY_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_site_looking_set, reserved), .count = 2},
};

static const ev_field work_page_release_wanted_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(work_page_release_wanted, request_num), .count = 1},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_page_release_wanted, run_id), .count = 1},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(work_page_release_wanted, state), .count = 1,
     .bounded = true, .low = WORK_PAGE_STATE_RELEASE_FIRST, .high = WORK_PAGE_STATE_RELEASES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_page_release_wanted, reserved), .count = 3},
};

static const ev_field work_page_released_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(work_page_released, request_num), .count = 1},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_page_released, run_id), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_page_released, reserved), .count = 4},
};

static const ev_field work_page_link_wanted_fields[] = {
    {.name = "plan_hash", .scalar = EV_U8, .offset = offsetof(work_page_link_wanted, plan_hash), .count = WORK_HASH_BYTES},
    {.name = "site_hash", .scalar = EV_U8, .offset = offsetof(work_page_link_wanted, site_hash), .count = WORK_HASH_BYTES},
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(work_page_link_wanted, request_num), .count = 1},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_page_link_wanted, run_id), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_page_link_wanted, reserved), .count = 4},
};

static const ev_field work_page_link_written_fields[] = {
    {.name = "request_num", .scalar = EV_U64, .offset = offsetof(work_page_link_written, request_num), .count = 1},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_page_link_written, run_id), .count = 1},
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(work_page_link_written, answer), .count = 1,
     .bounded = true, .low = WORK_PAGE_LINK_GOOD, .high = WORK_PAGE_LINK_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_page_link_written, reserved), .count = 3},
};

const ev_entry work_page_plan_loaded_entry = {
    .name = "work.page_plan_loaded", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_page_plan_loaded), .fields = work_page_plan_loaded_fields,
    .field_count = sizeof work_page_plan_loaded_fields / sizeof work_page_plan_loaded_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = WORK_PAGE_STEPS_TAIL_MAX,
    .tail_record_bytes = sizeof(work_page_step), .tail_fields = work_page_step_fields,
    .tail_field_count = sizeof work_page_step_fields / sizeof work_page_step_fields[0]};

const ev_entry work_page_run_started_entry = {
    .name = "work.page_run_started", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_page_run_started), .fields = work_page_run_started_fields,
    .field_count = sizeof work_page_run_started_fields / sizeof work_page_run_started_fields[0]};

const ev_entry work_page_moved_entry = {
    .name = "work.page_moved", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_page_moved), .fields = work_page_moved_fields,
    .field_count = sizeof work_page_moved_fields / sizeof work_page_moved_fields[0]};

const ev_entry work_page_asked_entry = {
    .name = "work.page_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_page_asked), .fields = work_page_asked_fields,
    .field_count = sizeof work_page_asked_fields / sizeof work_page_asked_fields[0]};

const ev_entry work_page_stopped_entry = {
    .name = "work.page_stopped", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_page_stopped), .fields = work_page_stopped_fields,
    .field_count = sizeof work_page_stopped_fields / sizeof work_page_stopped_fields[0]};

const ev_entry work_site_looking_set_entry = {
    .name = "work.site_looking_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_site_looking_set), .fields = work_site_looking_set_fields,
    .field_count = sizeof work_site_looking_set_fields / sizeof work_site_looking_set_fields[0]};

const ev_entry work_page_release_wanted_entry = {
    .name = "work.page_release_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_page_release_wanted), .fields = work_page_release_wanted_fields,
    .field_count = sizeof work_page_release_wanted_fields / sizeof work_page_release_wanted_fields[0]};

const ev_entry work_page_released_entry = {
    .name = "work.page_released", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_page_released), .fields = work_page_released_fields,
    .field_count = sizeof work_page_released_fields / sizeof work_page_released_fields[0]};

const ev_entry work_page_link_wanted_entry = {
    .name = "work.page_link_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_page_link_wanted), .fields = work_page_link_wanted_fields,
    .field_count = sizeof work_page_link_wanted_fields / sizeof work_page_link_wanted_fields[0]};

const ev_entry work_page_link_written_entry = {
    .name = "work.page_link_written", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_page_link_written), .fields = work_page_link_written_fields,
    .field_count = sizeof work_page_link_written_fields / sizeof work_page_link_written_fields[0]};
