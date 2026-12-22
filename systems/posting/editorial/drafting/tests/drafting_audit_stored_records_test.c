#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "drafting_audit_helpers.h"
#include "systems/posting/foreign/posting_foreign.h"

enum { DRAFTING_AUDIT_CONTENT_BUFFER = 8256 };

static drafting_state drafting_audit_records_state;
static unsigned char drafting_audit_records_content_payload[DRAFTING_AUDIT_CONTENT_BUFFER];

static calendar_event_set drafting_audit_calendar_base(void) {
    calendar_event_set event = {.start_utc = 100, .end_utc = 200, .brand = 1, .status = 1, .kind = 0};
    drafting_audit_fill_id(event.event_id, 1);
    return event;
}

static void drafting_audit_calendar_seed(ctest_t *test) {
    calendar_event_set event = drafting_audit_calendar_base();
    drafting_init(&drafting_audit_records_state);
    drafting_audit_accept(test, &drafting_audit_records_state,
                          &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET,
                                                      .len = sizeof event,
                                                      .payload = &event});
    CHECK_EQ_U64(test, drafting_audit_records_state.event_count, 1);
}

static void drafting_audit_content_set_field(calendar_event_content_set *event, uint32_t field_index,
                                             uint16_t value) {
    switch (field_index) {
        case 0: event->djs_bytes = value; break;
        case 1: event->description_en_bytes = value; break;
        case 2: event->description_bg_bytes = value; break;
        case 3: event->short_description_en_bytes = value; break;
        case 4: event->short_description_bg_bytes = value; break;
        case 5: event->dress_code_bytes = value; break;
        default: event->dress_code_bg_bytes = value; break;
    }
}

static void drafting_audit_content_build(uint32_t field_index, uint16_t field_value, uint32_t tail_len) {
    calendar_event_content_set event;
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    drafting_audit_content_set_field(&event, field_index, field_value);
    memset(drafting_audit_records_content_payload, 0, sizeof drafting_audit_records_content_payload);
    memcpy(drafting_audit_records_content_payload, &event, sizeof event);
    if (tail_len > 0) memset(drafting_audit_records_content_payload + sizeof event, 'a', tail_len);
}

static void drafting_audit_content_expect_drop(ctest_t *test, uint32_t field_index, uint16_t field_value,
                                               uint32_t tail_len) {
    drafting_audit_content_build(field_index, field_value, tail_len);
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET,
                                                    .len = (uint32_t)sizeof(calendar_event_content_set) + tail_len,
                                                    .payload = drafting_audit_records_content_payload});
}

static void drafting_audit_content_expect_accept(ctest_t *test, uint32_t field_index, uint16_t field_value) {
    const drafting_event *stored;
    drafting_audit_content_build(field_index, field_value, field_value);
    drafting_audit_accept(test, &drafting_audit_records_state,
                          &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET,
                                                      .len = (uint32_t)sizeof(calendar_event_content_set) + field_value,
                                                      .payload = drafting_audit_records_content_payload});
    stored = drafting_event_find(&drafting_audit_records_state, drafting_audit_calendar_base().event_id);
    CHECK(test, stored != NULL && stored->has_content == 1u);
}

static void t_calendar_event_set_brand_and_status_refusals(ctest_t *test) {
    calendar_event_set event = drafting_audit_calendar_base();
    drafting_audit_calendar_seed(test);
    event.brand = 0;
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
    event = drafting_audit_calendar_base();
    event.brand = 9;
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
    event = drafting_audit_calendar_base();
    event.status = 5;
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
}

static void t_calendar_event_set_kind_and_flags_refusals(ctest_t *test) {
    calendar_event_set event = drafting_audit_calendar_base();
    drafting_audit_calendar_seed(test);
    event.kind = 4;
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
    event = drafting_audit_calendar_base();
    event.flags = 2;
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
}

static void t_calendar_event_set_padding_and_time_refusals(ctest_t *test) {
    calendar_event_set event = drafting_audit_calendar_base();
    drafting_audit_calendar_seed(test);
    event.reserved[0] = 1;
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
    event = drafting_audit_calendar_base();
    event.end_utc = 99;
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
}

static void t_calendar_event_set_boundaries_accepted(ctest_t *test) {
    calendar_event_set event = {.start_utc = 100, .end_utc = 100, .brand = 8, .status = 4,
                                .kind = 3, .flags = 1};
    drafting_audit_fill_id(event.event_id, 2);
    drafting_init(&drafting_audit_records_state);
    drafting_audit_accept(test, &drafting_audit_records_state,
                          &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET,
                                                      .len = sizeof event,
                                                      .payload = &event});
    CHECK_EQ_U64(test, drafting_audit_records_state.event_count, 1);
    CHECK_EQ_U64(test, drafting_audit_records_state.events[0].core.brand, 8);
}

static void t_stored_event_set_bad_brand_leaves_no_placeholder(ctest_t *test) {
    calendar_event_set event = drafting_audit_calendar_base();
    event.brand = 0;
    drafting_init(&drafting_audit_records_state);
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
    CHECK_EQ_U64(test, drafting_audit_records_state.event_count, 0);
}

static void t_stored_bad_name_for_new_event_leaves_no_placeholder(ctest_t *test) {
    calendar_put_name event = {.text_bytes = 4};
    drafting_audit_fill_id(event.event_id, 7);
    drafting_init(&drafting_audit_records_state);
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_NAMED,
                                                    .len = sizeof event,
                                                    .payload = &event});
    CHECK_EQ_U64(test, drafting_audit_records_state.event_count, 0);
}

static void drafting_audit_text_case(ctest_t *test, uint16_t kind, uint16_t declared, uint32_t tail_len) {
    calendar_put_name event;
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.text_bytes = declared;
    memset(drafting_audit_records_content_payload, 0, sizeof drafting_audit_records_content_payload);
    memcpy(drafting_audit_records_content_payload, &event, sizeof event);
    if (tail_len > 0) memset(drafting_audit_records_content_payload + sizeof event, 'b', tail_len);
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = kind,
                                                    .len = (uint32_t)sizeof event + tail_len,
                                                    .payload = drafting_audit_records_content_payload});
}

static void t_calendar_name_and_slug_refusals(ctest_t *test) {
    calendar_put_name event;
    drafting_audit_calendar_seed(test);
    drafting_audit_text_case(test, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, 57, 57);
    drafting_audit_text_case(test, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, 10, 5);
    drafting_audit_text_case(test, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, 10, 11);
    drafting_audit_text_case(test, POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, 57, 57);
    drafting_audit_text_case(test, POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, 10, 5);
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.text_bytes = 3;
    event.reserved[0] = 1;
    memcpy(drafting_audit_records_content_payload, &event, sizeof event);
    memset(drafting_audit_records_content_payload + sizeof event, 'c', 3);
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_NAMED,
                                                    .len = (uint32_t)(sizeof event + 3),
                                                    .payload = drafting_audit_records_content_payload});
}

static void t_calendar_name_and_slug_store_at_56(ctest_t *test) {
    calendar_put_name event;
    const drafting_event *stored;
    drafting_audit_calendar_seed(test);
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.text_bytes = 56;
    memset(drafting_audit_records_content_payload, 0, 64);
    memcpy(drafting_audit_records_content_payload, &event, sizeof event);
    memset(drafting_audit_records_content_payload + sizeof event, 'd', 56);
    drafting_audit_accept(test, &drafting_audit_records_state,
                          &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_NAMED,
                                                      .len = (uint32_t)(sizeof event + 56),
                                                      .payload = drafting_audit_records_content_payload});
    event.text_bytes = 56;
    drafting_audit_accept(test, &drafting_audit_records_state,
                          &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED,
                                                      .len = (uint32_t)(sizeof event + 56),
                                                      .payload = drafting_audit_records_content_payload});
    stored = drafting_event_find(&drafting_audit_records_state, drafting_audit_calendar_base().event_id);
    CHECK(test, stored != NULL);
    if (stored != NULL) {
        CHECK_EQ_U64(test, stored->name_len, 56);
        CHECK_EQ_U64(test, stored->slug_len, 56);
    }
}

static void t_calendar_content_lengths_at_value_accepted(ctest_t *test) {
    static const uint16_t maxima[7] = {1024u, 4096u, 8192u, 512u, 1024u, 256u, 512u};
    drafting_audit_calendar_seed(test);
    for (uint32_t index = 0; index < 7u; index++) {
        drafting_audit_content_expect_accept(test, index, maxima[index]);
    }
}

static void t_calendar_content_lengths_one_past_refused(ctest_t *test) {
    static const uint16_t maxima[7] = {1024u, 4096u, 8192u, 512u, 1024u, 256u, 512u};
    drafting_audit_calendar_seed(test);
    for (uint32_t index = 0; index < 7u; index++) {
        drafting_audit_content_expect_drop(test, index, (uint16_t)(maxima[index] + 1u),
                                           (uint32_t)maxima[index] + 1u);
    }
}

static void t_calendar_content_tail_cut_and_padding_refused(ctest_t *test) {
    calendar_event_content_set event;
    drafting_audit_calendar_seed(test);
    drafting_audit_content_expect_drop(test, 0, 4, 3);
    drafting_audit_content_expect_drop(test, 0, 4, 5);
    drafting_audit_content_expect_drop(test, 0, 0, 1);
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.cut_fields = 128;
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
    event.cut_fields = 0;
    event.reserved[0] = 1;
    drafting_audit_drop(test, &drafting_audit_records_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
}


CTEST_SUITE("drafting_audit_stored_records",
            {"calendar_event_set_brand_and_status_refusals",
             t_calendar_event_set_brand_and_status_refusals},
            {"calendar_event_set_kind_and_flags_refusals",
             t_calendar_event_set_kind_and_flags_refusals},
            {"calendar_event_set_padding_and_time_refusals",
             t_calendar_event_set_padding_and_time_refusals},
            {"calendar_event_set_boundaries_accepted", t_calendar_event_set_boundaries_accepted},
            {"stored_bad_name_for_new_event_leaves_no_placeholder",
             t_stored_bad_name_for_new_event_leaves_no_placeholder},
            {"stored_event_set_bad_brand_leaves_no_placeholder",
             t_stored_event_set_bad_brand_leaves_no_placeholder},
            {"calendar_name_and_slug_refusals", t_calendar_name_and_slug_refusals},
            {"calendar_name_and_slug_store_at_56", t_calendar_name_and_slug_store_at_56},
            {"calendar_content_lengths_at_value_accepted", t_calendar_content_lengths_at_value_accepted},
            {"calendar_content_lengths_one_past_refused", t_calendar_content_lengths_one_past_refused},
            {"calendar_content_tail_cut_and_padding_refused", t_calendar_content_tail_cut_and_padding_refused})
