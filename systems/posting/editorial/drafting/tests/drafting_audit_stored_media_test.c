#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "drafting_audit_helpers.h"
#include "systems/posting/foreign/posting_foreign.h"

static drafting_state drafting_audit_media_state;
static unsigned char drafting_audit_tickets_payload[sizeof(calendar_event_tickets_set) + 16u * CALENDAR_TICKET_ROW_BYTES];
static unsigned char drafting_audit_images_payload[sizeof(calendar_event_images_set) + 16u * CALENDAR_IMAGE_ROW_BYTES];

static calendar_event_set drafting_audit_media_base(void) {
    calendar_event_set event = {.start_utc = 100, .end_utc = 200, .brand = 1, .status = 1, .kind = 0};
    drafting_audit_fill_id(event.event_id, 1);
    return event;
}

static void drafting_audit_media_seed(ctest_t *test) {
    calendar_event_set event = drafting_audit_media_base();
    drafting_init(&drafting_audit_media_state);
    drafting_audit_accept(test, &drafting_audit_media_state, &(const drafting_audit_case){
        .kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .len = sizeof event, .payload = &event});
    CHECK_EQ_U64(test, drafting_audit_media_state.event_count, 1);
}

static void drafting_audit_tickets_header(calendar_event_tickets_set *event, uint8_t count, uint8_t cut) {
    memset(event, 0, sizeof *event);
    drafting_audit_fill_id(event->event_id, 1);
    event->count = count;
    event->cut = cut;
}

static void drafting_audit_tickets_one_row(ctest_t *test, const calendar_ticket_row *row) {
    calendar_event_tickets_set event;
    drafting_audit_tickets_header(&event, 1, 0);
    memset(drafting_audit_tickets_payload, 0, sizeof drafting_audit_tickets_payload);
    memcpy(drafting_audit_tickets_payload, &event, sizeof event);
    memcpy(drafting_audit_tickets_payload + sizeof event, row, sizeof *row);
    drafting_audit_drop(test, &drafting_audit_media_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
                                                    .len = (uint32_t)(sizeof event + sizeof *row),
                                                    .payload = drafting_audit_tickets_payload});
}

static void drafting_audit_images_default_row(calendar_image_row *row) {
    memset(row, 0, sizeof *row);
    row->order = 1;
    row->var_len = 1;
    row->url_len = 9;
    row->variant[0] = 'a';
    memcpy(row->url, "https://a", 9);
}

static void drafting_audit_images_one_row(ctest_t *test, const calendar_image_row *row) {
    calendar_event_images_set event;
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.count = 1;
    memset(drafting_audit_images_payload, 0, sizeof drafting_audit_images_payload);
    memcpy(drafting_audit_images_payload, &event, sizeof event);
    memcpy(drafting_audit_images_payload + sizeof event, row, sizeof *row);
    drafting_audit_drop(test, &drafting_audit_media_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                                    .len = (uint32_t)(sizeof event + sizeof *row),
                                                    .payload = drafting_audit_images_payload});
}

static void t_calendar_tickets_header_refusals(ctest_t *test) {
    calendar_event_tickets_set event;
    drafting_audit_media_seed(test);
    drafting_audit_tickets_header(&event, 17, 0);
    drafting_audit_drop(test, &drafting_audit_media_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
    drafting_audit_tickets_header(&event, 0, 2);
    drafting_audit_drop(test, &drafting_audit_media_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
    drafting_audit_tickets_header(&event, 0, 0);
    event.reserved[0] = 1;
    drafting_audit_drop(test, &drafting_audit_media_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
}

static void t_calendar_tickets_row_refusals(ctest_t *test) {
    calendar_ticket_row row;
    drafting_audit_media_seed(test);
    memset(&row, 0, sizeof row);
    row.price = -1;
    drafting_audit_tickets_one_row(test, &row);
    memset(&row, 0, sizeof row);
    row.per_couple = 2;
    drafting_audit_tickets_one_row(test, &row);
    memset(&row, 0, sizeof row);
    row.en_len = 65;
    drafting_audit_tickets_one_row(test, &row);
    memset(&row, 0, sizeof row);
    row.bg_len = 129;
    drafting_audit_tickets_one_row(test, &row);
    memset(&row, 0, sizeof row);
    row.reserved[0] = 1;
    drafting_audit_tickets_one_row(test, &row);
}

static void t_calendar_tickets_tail_mismatch_refused(ctest_t *test) {
    calendar_event_tickets_set event;
    drafting_audit_media_seed(test);
    drafting_audit_tickets_header(&event, 1, 0);
    memset(drafting_audit_tickets_payload, 0, sizeof drafting_audit_tickets_payload);
    memcpy(drafting_audit_tickets_payload, &event, sizeof event);
    drafting_audit_drop(test, &drafting_audit_media_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
                                                    .len = (uint32_t)(sizeof event + CALENDAR_TICKET_ROW_BYTES - 1u),
                                                    .payload = drafting_audit_tickets_payload});
    drafting_audit_drop(test, &drafting_audit_media_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
                                                    .len = (uint32_t)(sizeof event + CALENDAR_TICKET_ROW_BYTES + 1u),
                                                    .payload = drafting_audit_tickets_payload});
}

static void t_calendar_tickets_count_boundaries_accepted(ctest_t *test) {
    calendar_event_tickets_set event;
    const drafting_event *stored;
    drafting_audit_media_seed(test);
    drafting_audit_tickets_header(&event, 16, 1);
    memset(drafting_audit_tickets_payload, 0, sizeof drafting_audit_tickets_payload);
    memcpy(drafting_audit_tickets_payload, &event, sizeof event);
    drafting_audit_accept(test, &drafting_audit_media_state,
                          &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
                                                      .len = (uint32_t)(sizeof event + 16u * CALENDAR_TICKET_ROW_BYTES),
                                                      .payload = drafting_audit_tickets_payload});
    stored = drafting_event_find(&drafting_audit_media_state, drafting_audit_media_base().event_id);
    CHECK(test, stored != NULL);
    if (stored != NULL) {
        CHECK_EQ_U64(test, stored->tickets_count, 16);
        CHECK_EQ_U64(test, stored->tickets_cut, 1);
    }
}

static void t_calendar_tickets_row_boundaries_accepted(ctest_t *test) {
    calendar_event_tickets_set event;
    calendar_ticket_row row;
    drafting_audit_media_seed(test);
    memset(&row, 0, sizeof row);
    row.price = 0;
    row.per_couple = 1;
    row.en_len = 64;
    row.bg_len = 128;
    drafting_audit_tickets_header(&event, 1, 0);
    memcpy(drafting_audit_tickets_payload, &event, sizeof event);
    memcpy(drafting_audit_tickets_payload + sizeof event, &row, sizeof row);
    drafting_audit_accept(test, &drafting_audit_media_state,
                          &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
                                                      .len = (uint32_t)(sizeof event + sizeof row),
                                                      .payload = drafting_audit_tickets_payload});
}

static void t_calendar_images_header_refusals(ctest_t *test) {
    calendar_event_images_set event;
    drafting_audit_media_seed(test);
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.count = 17;
    drafting_audit_drop(test, &drafting_audit_media_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
    event.count = 0;
    event.cut = 2;
    drafting_audit_drop(test, &drafting_audit_media_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
    event.cut = 0;
    event.reserved[0] = 1;
    drafting_audit_drop(test, &drafting_audit_media_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
}

static void t_calendar_images_row_refusals(ctest_t *test) {
    calendar_image_row row;
    drafting_audit_media_seed(test);
    drafting_audit_images_default_row(&row);
    row.var_len = 0;
    drafting_audit_images_one_row(test, &row);
    drafting_audit_images_default_row(&row);
    row.var_len = 33;
    drafting_audit_images_one_row(test, &row);
    drafting_audit_images_default_row(&row);
    row.url_len = 8;
    drafting_audit_images_one_row(test, &row);
    drafting_audit_images_default_row(&row);
    row.url_len = 257;
    drafting_audit_images_one_row(test, &row);
    drafting_audit_images_default_row(&row);
    row.reserved = 1;
    drafting_audit_images_one_row(test, &row);
    drafting_audit_images_default_row(&row);
    row.pad[0] = 1;
    drafting_audit_images_one_row(test, &row);
}

static void drafting_audit_images_one_row_accept(ctest_t *test, const calendar_image_row *row) {
    calendar_event_images_set event;
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.count = 1;
    event.cut = 1;
    memset(drafting_audit_images_payload, 0, sizeof drafting_audit_images_payload);
    memcpy(drafting_audit_images_payload, &event, sizeof event);
    memcpy(drafting_audit_images_payload + sizeof event, row, sizeof *row);
    drafting_audit_accept(test, &drafting_audit_media_state,
                          &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                                      .len = (uint32_t)(sizeof event + sizeof *row),
                                                      .payload = drafting_audit_images_payload});
}

static void t_calendar_images_variant_and_url_refusals(ctest_t *test) {
    calendar_image_row row;
    drafting_audit_media_seed(test);
    drafting_audit_images_default_row(&row);
    row.variant[0] = 'A';
    drafting_audit_images_one_row(test, &row);
    drafting_audit_images_default_row(&row);
    memcpy(row.variant, "bad_name", 8);
    row.var_len = 8;
    drafting_audit_images_one_row(test, &row);
    drafting_audit_images_default_row(&row);
    memcpy(row.url, "http://aa", 9);
    drafting_audit_images_one_row(test, &row);
    drafting_audit_images_default_row(&row);
    memcpy(row.url, "https:/xx", 9);
    drafting_audit_images_one_row(test, &row);
}

static void t_calendar_images_tail_mismatch_refused(ctest_t *test) {
    calendar_event_images_set event;
    drafting_audit_media_seed(test);
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.count = 1;
    memset(drafting_audit_images_payload, 0, sizeof drafting_audit_images_payload);
    memcpy(drafting_audit_images_payload, &event, sizeof event);
    drafting_audit_drop(test, &drafting_audit_media_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                                    .len = (uint32_t)(sizeof event + CALENDAR_IMAGE_ROW_BYTES - 1u),
                                                    .payload = drafting_audit_images_payload});
    drafting_audit_drop(test, &drafting_audit_media_state,
                        &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                                    .len = (uint32_t)(sizeof event + CALENDAR_IMAGE_ROW_BYTES + 1u),
                                                    .payload = drafting_audit_images_payload});
}

static void t_calendar_images_boundaries_accepted(ctest_t *test) {
    calendar_event_images_set event;
    calendar_image_row row;
    const drafting_event *stored;
    drafting_audit_media_seed(test);
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.count = 16;
    event.cut = 1;
    memset(drafting_audit_images_payload, 0, sizeof drafting_audit_images_payload);
    memcpy(drafting_audit_images_payload, &event, sizeof event);
    for (uint32_t index = 0; index < 16u; index++) {
        drafting_audit_images_default_row(&row);
        memcpy(drafting_audit_images_payload + sizeof event + index * sizeof row, &row, sizeof row);
    }
    drafting_audit_accept(test, &drafting_audit_media_state,
                          &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                                      .len = (uint32_t)(sizeof event + 16u * CALENDAR_IMAGE_ROW_BYTES),
                                                      .payload = drafting_audit_images_payload});
    stored = drafting_event_find(&drafting_audit_media_state, drafting_audit_media_base().event_id);
    CHECK(test, stored != NULL);
    if (stored != NULL) {
        CHECK_EQ_U64(test, stored->images_count, 16);
        CHECK_EQ_U64(test, stored->images_cut, 1);
    }
}

static void t_calendar_images_max_row_accepted(ctest_t *test) {
    calendar_image_row row;
    drafting_audit_media_seed(test);
    drafting_audit_images_default_row(&row);
    row.var_len = 32;
    row.url_len = 256;
    memset(row.variant, 'a', 32);
    memset(row.url, 'b', 256);
    memcpy(row.url, "https://", 8);
    drafting_audit_images_one_row_accept(test, &row);
}
CTEST_SUITE("drafting_audit_stored_media",
            {"calendar_tickets_header_refusals", t_calendar_tickets_header_refusals},
            {"calendar_tickets_row_refusals", t_calendar_tickets_row_refusals},
            {"calendar_tickets_tail_mismatch_refused", t_calendar_tickets_tail_mismatch_refused},
            {"calendar_tickets_count_boundaries_accepted", t_calendar_tickets_count_boundaries_accepted},
            {"calendar_tickets_row_boundaries_accepted", t_calendar_tickets_row_boundaries_accepted},
            {"calendar_images_header_refusals", t_calendar_images_header_refusals},
            {"calendar_images_row_refusals", t_calendar_images_row_refusals},
            {"calendar_images_variant_and_url_refusals", t_calendar_images_variant_and_url_refusals},
            {"calendar_images_tail_mismatch_refused", t_calendar_images_tail_mismatch_refused},
            {"calendar_images_boundaries_accepted", t_calendar_images_boundaries_accepted},
            {"calendar_images_max_row_accepted", t_calendar_images_max_row_accepted})
