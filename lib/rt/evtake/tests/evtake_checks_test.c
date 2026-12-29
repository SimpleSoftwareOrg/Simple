#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtake/tests/evtake_kit.h"

static evtake_kit kit;
static evtake_snapshot before;
static _Alignas(8) unsigned char sample[EVTAKE_KIT_AREA_BYTES];

static uint32_t second_offset(uint32_t len) {
    rawfile_record first;
    if (!rawfile_parse(sample, len, 0, &first)) return 0;
    return first.size;
}

static uint32_t setup_sample(uint32_t *out_second) {
    uint32_t len = evtake_kit_make_sample(&kit, sample, sizeof sample);
    evtake_kit_save(&kit, &before);
    if (out_second != NULL) *out_second = second_offset(len);
    return len;
}

static bool refused_unchanged(uint32_t len, evtake_rc expected, uint32_t record_index) {
    evtake_rc result = evtake_kit_take(&kit, sample, len, &kit.report);
    if (result != expected || kit.report.result != expected) return false;
    if (kit.report.record != record_index) return false;
    return evtake_kit_same(&kit, &before) && evtake_kit_guards_hold(&kit);
}

static void reseal_at(uint32_t offset, uint32_t len) {
    (void)rawfile_seal(sample + offset, len - offset);
}

static void t_framing_and_sum_are_refused(ctest_t *test) {
    uint32_t second = 0;
    uint32_t len = setup_sample(&second);
    CHECK(test, refused_unchanged(0, EVTAKE_FRAMING, 0));
    CHECK(test, refused_unchanged(len - 4u, EVTAKE_FRAMING, 0));
    CHECK(test, refused_unchanged(len - 8u, EVTAKE_FRAMING, 2));
    sample[second + 50] ^= 0x01;
    CHECK(test, refused_unchanged(len, EVTAKE_FRAMING, 1));
    setup_sample(&second);
    sample[second + 11] = 1;
    reseal_at(second, len);
    CHECK(test, refused_unchanged(len, EVTAKE_FRAMING, 1));
}

static void t_input_mismatch_is_refused(ctest_t *test) {
    uint32_t len = setup_sample(NULL);
    sample[RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + 16] ^= 0x01;
    reseal_at(0, len);
    CHECK(test, refused_unchanged(len, EVTAKE_INPUT_MISMATCH, 0));
    CHECK(test, kit.report.kind == EVTAKE_DESK_ASK);
    setup_sample(NULL);
    evtake_kit_store64(sample + RAWFILE_EVENT_HEAD_AT + 16, 1);
    reseal_at(0, len);
    CHECK(test, refused_unchanged(len, EVTAKE_INPUT_MISMATCH, 0));
    setup_sample(NULL);
    evtake_kit_store16(sample + RAWFILE_EVENT_HEAD_AT + 6, 3);
    reseal_at(0, len);
    CHECK(test, refused_unchanged(len, EVTAKE_INPUT_MISMATCH, 0));
}

static void t_a_record_of_another_system_is_refused(ctest_t *test) {
    uint32_t second = 0;
    uint32_t len = setup_sample(&second);
    evtake_kit_store16(sample + 8, EVTAKE_TALLY + 1u);
    reseal_at(0, len);
    CHECK(test, refused_unchanged(len, EVTAKE_INPUT_MISMATCH, 0));
    setup_sample(&second);
    evtake_kit_store16(sample + second + 8, EVTAKE_TALLY + 1u);
    reseal_at(second, len);
    CHECK(test, refused_unchanged(len, EVTAKE_SYSTEM, 1));
}

static void t_non_event_record_after_input_is_refused(ctest_t *test) {
    uint32_t second = 0;
    uint32_t len = setup_sample(&second);
    rawfile_origin origin = {.system = EVTAKE_TALLY + 1u, .seq = 9, .offset = 64, .crc = 0};
    rawfile_event event = {.system = EVTAKE_FRONT + 1u,
                           .origin = &origin,
                           .head = {.len = sizeof(evtake_count_add),
                                    .kind = EVTAKE_FRONT_ADD,
                                    .reserved = 0,
                                    .seq = EVTAKE_KIT_SEQ + 1u,
                                    .cause = EVTAKE_KIT_SEQ,
                                    .time_us = evtake_kit_time}};
    uint32_t first_len = second;
    uint32_t size = rawfile_put_event(sample + first_len, sizeof sample - first_len, &event);
    CHECK(test, size > 0 && rawfile_seal(sample + first_len, size));
    CHECK(test, len > first_len);
    CHECK(test, refused_unchanged(first_len + size, EVTAKE_TYPE, 1));
    CHECK(test, kit.report.kind == EVTAKE_FRONT_ADD);
}

static bool write_bodyless_frame(uint32_t offset, uint32_t size, rawfile_type type) {
    memset(sample + offset, 0, size);
    evtake_kit_store32(sample + offset + 4u, size);
    sample[offset + 10u] = (unsigned char)type;
    return rawfile_seal(sample + offset, size);
}

static bool non_event_no_kind(uint32_t len, evtake_rc expected, uint32_t record_index) {
    return refused_unchanged(len, expected, record_index) && kit.report.kind == EV_NO_KIND;
}

static void t_non_event_refusal_reports_no_kind(ctest_t *test) {
    uint32_t second = 0;
    setup_sample(&second);
    CHECK(test, write_bodyless_frame(0, RAWFILE_COMMIT_BYTES, RAWFILE_COMMIT));
    CHECK(test, non_event_no_kind(RAWFILE_COMMIT_BYTES, EVTAKE_INPUT_MISMATCH, 0));
    setup_sample(&second);
    CHECK(test, write_bodyless_frame(second, RAWFILE_COMMIT_BYTES, RAWFILE_COMMIT));
    CHECK(test, non_event_no_kind(second + RAWFILE_COMMIT_BYTES, EVTAKE_SYSTEM, 1));
    setup_sample(&second);
    CHECK(test, write_bodyless_frame(0, RAWFILE_FRAME_BYTES, RAWFILE_OPEN));
    CHECK(test, non_event_no_kind(RAWFILE_FRAME_BYTES, EVTAKE_INPUT_MISMATCH, 0));
    setup_sample(&second);
    CHECK(test, write_bodyless_frame(second, RAWFILE_FRAME_BYTES, RAWFILE_OPEN));
    CHECK(test, non_event_no_kind(second + RAWFILE_FRAME_BYTES, EVTAKE_SYSTEM, 1));
}

static void t_wrong_sequence_is_refused(ctest_t *test) {
    uint32_t second = 0;
    uint32_t len = setup_sample(&second);
    evtake_kit_store64(sample + second + RAWFILE_EVENT_HEAD_AT + 8, EVTAKE_KIT_SEQ + 2u);
    reseal_at(second, len);
    CHECK(test, refused_unchanged(len, EVTAKE_SEQUENCE, 1));
    setup_sample(&second);
    evtake_kit_store64(sample + second + RAWFILE_EVENT_HEAD_AT + 8, EVTAKE_KIT_SEQ);
    reseal_at(second, len);
    CHECK(test, refused_unchanged(len, EVTAKE_SEQUENCE, 1));
}

static void t_wrong_cause_is_refused(ctest_t *test) {
    uint32_t second = 0;
    uint32_t len = setup_sample(&second);
    uint32_t third;
    rawfile_record rec2;
    evtake_kit_store64(sample + second + RAWFILE_EVENT_HEAD_AT + 16, EVTAKE_KIT_SEQ - 1u);
    reseal_at(second, len);
    CHECK(test, refused_unchanged(len, EVTAKE_CAUSE, 1));
    setup_sample(&second);
    evtake_kit_store64(sample + second + RAWFILE_EVENT_HEAD_AT + 16, EVTAKE_KIT_SEQ + 1u);
    reseal_at(second, len);
    CHECK(test, refused_unchanged(len, EVTAKE_CAUSE, 1));
    setup_sample(&second);
    CHECK(test, rawfile_parse(sample + second, len - second, second, &rec2));
    third = second + rec2.size;
    evtake_kit_store64(sample + second + RAWFILE_EVENT_HEAD_AT + 16, EVTAKE_KIT_SEQ + 1u);
    CHECK(test, refused_unchanged(len, EVTAKE_FRAMING, 1));
    setup_sample(&second);
    evtake_kit_store64(sample + second + RAWFILE_EVENT_HEAD_AT + 16, EVTAKE_KIT_SEQ - 1u);
    evtake_kit_store16(sample + second + RAWFILE_EVENT_HEAD_AT + 4, EVTAKE_DESK_UNUSED + 5);
    reseal_at(second, len);
    CHECK(test, refused_unchanged(len, EVTAKE_CAUSE, 1));
    setup_sample(&second);
    evtake_kit_store64(sample + third + RAWFILE_EVENT_HEAD_AT + 16, EVTAKE_KIT_SEQ);
    reseal_at(third, len);
    CHECK(test, evtake_kit_take(&kit, sample, len, &kit.report) == EVTAKE_OK);
}

static const ev_field chain_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = 0, .count = 1},
};

static const ev_entry chain_a_entry = {.name = "hop.first", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                       .fixed_bytes = 8, .fields = chain_fields, .field_count = 1};
static const ev_entry chain_b_entry = {.name = "hop.second", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                       .fixed_bytes = 8, .fields = chain_fields, .field_count = 1};
static const ev_entry chain_c_entry = {.name = "hop.third", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                       .fixed_bytes = 8, .fields = chain_fields, .field_count = 1};

static void chain_noop_handle(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static void chain_noop_fold(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static const ev_emit chain_first_emits[] = {
    {.kind = EV_SCOPE_KINDS + 1, .most = 1, .entry = &chain_b_entry},
    {.kind = EV_SCOPE_KINDS + 2, .most = 1, .entry = &chain_c_entry},
};

static const ev_emit chain_second_emits[] = {
    {.kind = EV_SCOPE_KINDS + 2, .most = 1, .entry = &chain_c_entry},
};

static const ev_handler chain_handlers[] = {
    {.kind = EV_SCOPE_KINDS, .least = 8, .entry = &chain_a_entry, .handle = chain_noop_handle,
     .emits = chain_first_emits, .emit_count = 2},
    {.kind = EV_SCOPE_KINDS + 1, .least = 8, .entry = &chain_b_entry, .handle = chain_noop_handle,
     .emits = chain_second_emits, .emit_count = 1},
};

static const ev_fold chain_folds[] = {
    {.kind = EV_SCOPE_KINDS, .least = 8, .entry = &chain_a_entry, .fold = chain_noop_fold},
};

static uint64_t chain_storage;

static const ev_selector chain_selectors[] = {
    {.name = "hop.seen", .offset = 0, .bytes = sizeof chain_storage, .folds = chain_folds, .fold_count = 1},
};

static const ev_module chain_module = {.name = "hop.mod", .handlers = chain_handlers, .handler_count = 2,
                                       .selectors = chain_selectors, .selector_count = 1,
                                       .state_bytes = sizeof chain_storage};

static const ev_instance chain_instances[] = {
    {.module = &chain_module, .state = &chain_storage, .state_bytes = sizeof chain_storage},
};

static const ev_entry *const chain_entries[] = {&chain_a_entry, &chain_b_entry, &chain_c_entry};

static const ev_catalog chain_catalog = {.name = "way.hop", .scope = 1, .entries = chain_entries, .entry_count = 3};

static const ev_subsystem chain_subsystems[] = {
    {.name = "hop", .catalog = &chain_catalog, .instances = chain_instances, .instance_count = 1},
};

static const ev_kind_ref chain_inputs[] = {{.kind = EV_SCOPE_KINDS, .entry = &chain_a_entry}};

static const ev_system chain_system = {.name = "way", .subsystems = chain_subsystems, .subsystem_count = 1,
                                       .inputs = chain_inputs, .input_count = 1, .step_bytes = EVTAKE_STEP_BYTES,
                                       .inbox_bytes = 256, .inbox_inputs = 4};

static const ev_system *const chain_systems[] = {&chain_system};

static const ev_application chain_app = {.name = "way", .systems = chain_systems, .system_count = 1};

static void t_decreasing_cause_is_refused(ctest_t *test) {
    uint64_t item = 5;
    evtake_kit_buf buf = {.bytes = sample, .offset = 0, .cap = sizeof sample};
    ev_head head = {.len = sizeof item, .kind = EV_SCOPE_KINDS, .reserved = 0, .seq = EVTAKE_KIT_SEQ, .cause = 0,
                    .time_us = evtake_kit_time};
    CHECK(test, evtake_kit_open(&kit, &chain_app));
    memcpy(kit.payload, &item, sizeof item);
    kit.input = (evstep_input){.system = 0, .stored = false, .origin = NULL, .head = head, .payload = kit.payload};
    CHECK(test, evtake_kit_append_event(&buf, 1, &head, &item) > 0);
    head = (ev_head){.len = sizeof item, .kind = EV_SCOPE_KINDS + 1, .reserved = 0,
                     .seq = EVTAKE_KIT_SEQ + 1u, .cause = EVTAKE_KIT_SEQ, .time_us = evtake_kit_time};
    CHECK(test, evtake_kit_append_event(&buf, 1, &head, &item) > 0);
    head = (ev_head){.len = sizeof item, .kind = EV_SCOPE_KINDS + 2, .reserved = 0,
                     .seq = EVTAKE_KIT_SEQ + 2u, .cause = EVTAKE_KIT_SEQ + 1u, .time_us = evtake_kit_time};
    CHECK(test, evtake_kit_append_event(&buf, 1, &head, &item) > 0);
    head = (ev_head){.len = sizeof item, .kind = EV_SCOPE_KINDS + 2, .reserved = 0,
                     .seq = EVTAKE_KIT_SEQ + 3u, .cause = EVTAKE_KIT_SEQ, .time_us = evtake_kit_time};
    CHECK(test, evtake_kit_append_event(&buf, 1, &head, &item) > 0);
    evtake_kit_save(&kit, &before);
    CHECK(test, refused_unchanged(buf.offset, EVTAKE_CAUSE, 3));
}

static void t_wrong_time_is_refused(ctest_t *test) {
    uint32_t second = 0;
    uint32_t len = setup_sample(&second);
    evtake_kit_store64(sample + second + RAWFILE_EVENT_HEAD_AT + 24, (uint64_t)(evtake_kit_time + 1));
    reseal_at(second, len);
    CHECK(test, refused_unchanged(len, EVTAKE_TIME, 1));
}

static void t_nonzero_version_is_refused(ctest_t *test) {
    uint32_t second = 0;
    uint32_t len = setup_sample(&second);
    evtake_kit_store16(sample + second + RAWFILE_EVENT_HEAD_AT + 6, 2);
    reseal_at(second, len);
    CHECK(test, refused_unchanged(len, EVTAKE_VERSION, 1));
}

static void t_unknown_kind_is_refused(ctest_t *test) {
    uint32_t second = 0;
    uint32_t len = setup_sample(&second);
    evtake_kit_store16(sample + second + RAWFILE_EVENT_HEAD_AT + 4, EVTAKE_DESK_UNUSED + 5);
    reseal_at(second, len);
    CHECK(test, refused_unchanged(len, EVTAKE_KIND, 1));
}

static void t_unemitted_kind_and_refusal_record_are_refused(ctest_t *test) {
    uint32_t second = 0;
    uint32_t len = setup_sample(&second);
    ev_step_refused refused;
    uint32_t size;
    ev_head head;
    evtake_kit_buf buf = {.bytes = sample, .offset = second, .cap = sizeof sample};
    evtake_kit_store16(sample + second + RAWFILE_EVENT_HEAD_AT + 4, EVTAKE_DESK_UNUSED);
    reseal_at(second, len);
    CHECK(test, refused_unchanged(len, EVTAKE_NOT_EMITTED, 1));
    setup_sample(&second);
    memset(&refused, 0, sizeof refused);
    refused.at_seq = EVTAKE_KIT_SEQ;
    refused.reason = EV_REFUSED_OPEN_RESERVATION;
    refused.kind = EVTAKE_DESK_ASK;
    refused.emit_kind = EV_NO_KIND;
    head = (ev_head){.len = sizeof refused, .kind = EV_KIND_STEP_REFUSED, .reserved = 0,
                     .seq = EVTAKE_KIT_SEQ + 1u, .cause = EVTAKE_KIT_SEQ, .time_us = evtake_kit_time};
    size = evtake_kit_append_event(&buf, EVTAKE_FRONT + 1u, &head, &refused);
    CHECK(test, size > 0);
    CHECK(test, refused_unchanged(buf.offset, EVTAKE_NOT_EMITTED, 1));
}

static void t_bad_emitted_layout_is_refused(ctest_t *test) {
    ev_started started = {.starts = 1};
    evtake_mark_note note = {.starts = 1, .system = EVTAKE_TALLY + 1u, .reserved = 1, .spare = 0};
    evtake_kit_buf buf = {.bytes = sample, .offset = 0, .cap = sizeof sample};
    ev_head head;
    CHECK(test, evtake_kit_open(&kit, &evtake_app));
    evtake_kit_started(&kit, EVTAKE_TALLY, 1);
    head = kit.input.head;
    CHECK(test, evtake_kit_append_event(&buf, EVTAKE_TALLY + 1u, &head, &started) > 0);
    head = (ev_head){.len = sizeof note, .kind = EVTAKE_TALLY_MARK, .reserved = 0,
                     .seq = EVTAKE_KIT_SEQ + 1u, .cause = EVTAKE_KIT_SEQ, .time_us = evtake_kit_time};
    CHECK(test, evtake_kit_append_event(&buf, EVTAKE_TALLY + 1u, &head, &note) > 0);
    evtake_kit_save(&kit, &before);
    CHECK(test, refused_unchanged(buf.offset, EVTAKE_LAYOUT, 1));
}

static void t_out_of_range_emitted_value_is_refused(ctest_t *test) {
    uint32_t second = 0;
    uint32_t len = setup_sample(&second);
    evtake_kit_store16(sample + second + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + 12, EVTAKE_ADD_MAX_MODE + 1u);
    reseal_at(second, len);
    CHECK(test, refused_unchanged(len, EVTAKE_VALUES, 1));
}

CTEST_SUITE("evtake_checks",
            {"framing_and_sum_are_refused", t_framing_and_sum_are_refused},
            {"a_record_of_another_system_is_refused", t_a_record_of_another_system_is_refused},
            {"input_mismatch_is_refused", t_input_mismatch_is_refused},
            {"non_event_record_after_input_is_refused", t_non_event_record_after_input_is_refused},
            {"non_event_refusal_reports_no_kind", t_non_event_refusal_reports_no_kind},
            {"wrong_sequence_is_refused", t_wrong_sequence_is_refused},
            {"wrong_cause_is_refused", t_wrong_cause_is_refused},
            {"decreasing_cause_is_refused", t_decreasing_cause_is_refused},
            {"wrong_time_is_refused", t_wrong_time_is_refused},
            {"nonzero_version_is_refused", t_nonzero_version_is_refused},
            {"unknown_kind_is_refused", t_unknown_kind_is_refused},
            {"unemitted_kind_and_refusal_record_are_refused", t_unemitted_kind_and_refusal_record_are_refused},
            {"bad_emitted_layout_is_refused", t_bad_emitted_layout_is_refused},
            {"out_of_range_emitted_value_is_refused", t_out_of_range_emitted_value_is_refused})
