#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "drafting_audit_helpers.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

enum { DRAFTING_AUDIT_HANDLER_BUFFER = 20000 };

static unsigned char drafting_audit_handler_payload[DRAFTING_AUDIT_HANDLER_BUFFER];

static calendar_event_set drafting_audit_handler_event(void) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    drafting_audit_fill_id(event.event_id, 1);
    return event;
}

static void drafting_audit_handler_seed(ctest_t *test) {
    calendar_event_set event = drafting_audit_handler_event();
    drafting_audit_bench_open(test);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    drafting_bench_forget();
}

static void drafting_audit_handler_text_payload(uint16_t kind, uint16_t declared, uint32_t tail_len,
                                                uint8_t reserved_byte) {
    calendar_put_name event;
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.text_bytes = declared;
    event.reserved[0] = reserved_byte;
    memset(drafting_audit_handler_payload, 0, 128);
    memcpy(drafting_audit_handler_payload, &event, sizeof event);
    if (tail_len > 0) memset(drafting_audit_handler_payload + sizeof event, 'h', tail_len);
    (void)kind;
}

static void drafting_audit_handler_text_refused(ctest_t *test, uint16_t kind, uint16_t declared, uint32_t tail_len) {
    drafting_audit_handler_text_payload(kind, declared, tail_len, 0);
    drafting_audit_expect_bench_layout_refused(test, kind, drafting_audit_handler_payload,
                                               (uint32_t)(sizeof(calendar_put_name) + tail_len));
}

static void drafting_audit_handler_content_header(calendar_event_content_set *event) {
    memset(event, 0, sizeof *event);
    drafting_audit_fill_id(event->event_id, 1);
}

static void drafting_audit_handler_content_refused(ctest_t *test, const calendar_event_content_set *event,
                                                   uint32_t tail_len) {
    memset(drafting_audit_handler_payload, 0, sizeof drafting_audit_handler_payload);
    memcpy(drafting_audit_handler_payload, event, sizeof *event);
    if (tail_len > 0) memset(drafting_audit_handler_payload + sizeof *event, 'h', tail_len);
    drafting_audit_expect_bench_dropped(test, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET,
                                        drafting_audit_handler_payload,
                                        (uint32_t)sizeof *event + tail_len);
}

static void drafting_audit_handler_ticket_row(calendar_ticket_row *row) {
    memset(row, 0, sizeof *row);
}

static void drafting_audit_handler_tickets_one_refused(ctest_t *test, const calendar_ticket_row *row, uint8_t cut) {
    calendar_event_tickets_set event;
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.count = 1;
    event.cut = cut;
    memset(drafting_audit_handler_payload, 0, sizeof drafting_audit_handler_payload);
    memcpy(drafting_audit_handler_payload, &event, sizeof event);
    memcpy(drafting_audit_handler_payload + sizeof event, row, sizeof *row);
    drafting_audit_expect_bench_dropped(test, POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
                                        drafting_audit_handler_payload,
                                        (uint32_t)(sizeof event + sizeof *row));
}

static void drafting_audit_handler_image_default(calendar_image_row *row) {
    memset(row, 0, sizeof *row);
    row->order = 1;
    row->var_len = 1;
    row->url_len = 9;
    row->variant[0] = 'a';
    memcpy(row->url, "https://a", 9);
}

static void drafting_audit_handler_images_one_refused(ctest_t *test, const calendar_image_row *row, uint8_t cut) {
    calendar_event_images_set event;
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.count = 1;
    event.cut = cut;
    memset(drafting_audit_handler_payload, 0, sizeof drafting_audit_handler_payload);
    memcpy(drafting_audit_handler_payload, &event, sizeof event);
    memcpy(drafting_audit_handler_payload + sizeof event, row, sizeof *row);
    drafting_audit_expect_bench_dropped(test, POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                        drafting_audit_handler_payload,
                                        (uint32_t)(sizeof event + sizeof *row));
}

static void t_handler_event_set_core_refusals(ctest_t *test) {
    calendar_event_set event;
    drafting_audit_handler_seed(test);
    event = drafting_audit_handler_event();
    event.brand = 0;
    drafting_audit_expect_bench_dropped(test, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
    event = drafting_audit_handler_event();
    event.brand = 9;
    drafting_audit_expect_bench_dropped(test, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
    event = drafting_audit_handler_event();
    event.status = 5;
    drafting_audit_expect_bench_dropped(test, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
    event = drafting_audit_handler_event();
    event.kind = 4;
    drafting_audit_expect_bench_dropped(test, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
    event = drafting_audit_handler_event();
    event.flags = 2;
    drafting_audit_expect_bench_dropped(test, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
    event = drafting_audit_handler_event();
    event.end_utc = event.start_utc - 1;
    drafting_audit_expect_bench_dropped(test, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

static void t_handler_event_set_padding_and_length_refused(ctest_t *test) {
    calendar_event_set event = drafting_audit_handler_event();
    drafting_audit_handler_seed(test);
    event.reserved[0] = 1;
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event - 1u);
}

static void t_handler_name_and_slug_refusals(ctest_t *test) {
    drafting_audit_handler_seed(test);
    drafting_audit_handler_text_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, 57, 57);
    drafting_audit_handler_text_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, 10, 5);
    drafting_audit_handler_text_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, 10, 11);
    drafting_audit_handler_text_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, 57, 57);
    drafting_audit_handler_text_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, 10, 5);
}

static void t_handler_name_and_slug_padding_refused(ctest_t *test) {
    const uint32_t length = (uint32_t)(sizeof(calendar_put_name) + 3u);
    drafting_audit_handler_seed(test);
    drafting_audit_handler_text_payload(POSTING_FOREIGN_CALENDAR_EVENT_NAMED, 3, 3, 1);
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_NAMED,
                                               drafting_audit_handler_payload, length);
    drafting_audit_handler_text_payload(POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, 3, 3, 1);
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED,
                                               drafting_audit_handler_payload, length);
}

static void t_handler_content_refusals(ctest_t *test) {
    calendar_event_content_set event;
    drafting_audit_handler_seed(test);
    drafting_audit_handler_content_header(&event);
    event.cut_fields = 128;
    drafting_audit_handler_content_refused(test, &event, 0);
    drafting_audit_handler_content_header(&event);
    event.djs_bytes = 1025;
    drafting_audit_handler_content_refused(test, &event, 1025);
    drafting_audit_handler_content_header(&event);
    event.description_en_bytes = 4097;
    drafting_audit_handler_content_refused(test, &event, 4097);
}

static void t_handler_content_padding_and_tail_refusals(ctest_t *test) {
    calendar_event_content_set event;
    drafting_audit_handler_seed(test);
    drafting_audit_handler_content_header(&event);
    event.reserved[0] = 1;
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET,
                                               &event, sizeof event);
    drafting_audit_handler_content_header(&event);
    event.djs_bytes = 4;
    memset(drafting_audit_handler_payload, 0, 64);
    memcpy(drafting_audit_handler_payload, &event, sizeof event);
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET,
                                               drafting_audit_handler_payload,
                                               (uint32_t)(sizeof event + 3));
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET,
                                               drafting_audit_handler_payload,
                                               (uint32_t)(sizeof event + 5));
}

static void t_handler_tickets_refusals(ctest_t *test) {
    calendar_ticket_row row;
    drafting_audit_handler_seed(test);
    drafting_audit_handler_ticket_row(&row);
    row.price = -1;
    drafting_audit_handler_tickets_one_refused(test, &row, 0);
    drafting_audit_handler_ticket_row(&row);
    row.per_couple = 2;
    drafting_audit_handler_tickets_one_refused(test, &row, 0);
    drafting_audit_handler_ticket_row(&row);
    row.en_len = 65;
    drafting_audit_handler_tickets_one_refused(test, &row, 0);
    drafting_audit_handler_ticket_row(&row);
    row.bg_len = 129;
    drafting_audit_handler_tickets_one_refused(test, &row, 0);
    drafting_audit_handler_ticket_row(&row);
    drafting_audit_handler_tickets_one_refused(test, &row, 2);
}

static void t_handler_tickets_padding_and_tail_refusals(ctest_t *test) {
    calendar_event_tickets_set event;
    calendar_ticket_row row;
    drafting_audit_handler_seed(test);
    drafting_audit_handler_ticket_row(&row);
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.count = 1;
    drafting_audit_handler_ticket_row(&row);
    row.reserved[0] = 1;
    memset(drafting_audit_handler_payload, 0, 512);
    memcpy(drafting_audit_handler_payload, &event, sizeof event);
    memcpy(drafting_audit_handler_payload + sizeof event, &row, sizeof row);
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
                                               drafting_audit_handler_payload,
                                               (uint32_t)(sizeof event + sizeof row));
    event.reserved[0] = 1;
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
                                               &event, sizeof event);
    event.reserved[0] = 0;
    memcpy(drafting_audit_handler_payload, &event, sizeof event);
    memset(drafting_audit_handler_payload + sizeof event, 0, sizeof row);
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
                                               drafting_audit_handler_payload,
                                               (uint32_t)(sizeof event + sizeof row - 1u));
}

static void t_handler_images_refusals(ctest_t *test) {
    calendar_image_row row;
    drafting_audit_handler_seed(test);
    drafting_audit_handler_image_default(&row);
    row.var_len = 0;
    drafting_audit_handler_images_one_refused(test, &row, 0);
    drafting_audit_handler_image_default(&row);
    row.var_len = 33;
    drafting_audit_handler_images_one_refused(test, &row, 0);
    drafting_audit_handler_image_default(&row);
    row.url_len = 8;
    drafting_audit_handler_images_one_refused(test, &row, 0);
    drafting_audit_handler_image_default(&row);
    row.url_len = 257;
    drafting_audit_handler_images_one_refused(test, &row, 0);
    drafting_audit_handler_image_default(&row);
    row.variant[0] = 'A';
    drafting_audit_handler_images_one_refused(test, &row, 0);
    drafting_audit_handler_image_default(&row);
    memcpy(row.url, "http://aa", 9);
    drafting_audit_handler_images_one_refused(test, &row, 0);
    drafting_audit_handler_image_default(&row);
    drafting_audit_handler_images_one_refused(test, &row, 2);
}

static void t_handler_images_padding_refusals(ctest_t *test) {
    calendar_event_images_set event;
    calendar_image_row row;
    drafting_audit_handler_seed(test);
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.count = 1;
    drafting_audit_handler_image_default(&row);
    row.reserved = 1;
    memset(drafting_audit_handler_payload, 0, 512);
    memcpy(drafting_audit_handler_payload, &event, sizeof event);
    memcpy(drafting_audit_handler_payload + sizeof event, &row, sizeof row);
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                               drafting_audit_handler_payload,
                                               (uint32_t)(sizeof event + sizeof row));
    row.reserved = 0;
    row.pad[0] = 1;
    memcpy(drafting_audit_handler_payload + sizeof event, &row, sizeof row);
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                               drafting_audit_handler_payload,
                                               (uint32_t)(sizeof event + sizeof row));
}

static void t_handler_images_length_and_tail_refusals(ctest_t *test) {
    calendar_event_images_set event;
    calendar_image_row row;
    drafting_audit_handler_seed(test);
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.event_id, 1);
    event.count = 1;
    event.reserved[0] = 1;
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                               &event, sizeof event);
    event.reserved[0] = 0;
    event.count = 17;
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                               &event, sizeof event);
    event.count = 1;
    drafting_audit_handler_image_default(&row);
    memcpy(drafting_audit_handler_payload, &event, sizeof event);
    memcpy(drafting_audit_handler_payload + sizeof event, &row, sizeof row);
    drafting_audit_expect_bench_layout_refused(test, POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                                               drafting_audit_handler_payload,
                                               (uint32_t)(sizeof event + sizeof row - 1u));
}

static void t_handler_removed_unknown_id_emits_nothing(ctest_t *test) {
    calendar_drop_event event;
    const drafting_state *state;
    drafting_audit_bench_open(test);
    state = drafting_bench_state();
    drafting_audit_fill_id(event.event_id, 99);
    CHECK_EQ_I64(test, drafting_bench_deliver(POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, &event, sizeof event),
                 EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_total(), 0);
    CHECK_EQ_U64(test, state->unapplied, 1);
}

CTEST_SUITE("drafting_audit_handlers_calendar",
            {"handler_event_set_core_refusals", t_handler_event_set_core_refusals},
            {"handler_event_set_padding_and_length_refused", t_handler_event_set_padding_and_length_refused},
            {"handler_name_and_slug_refusals", t_handler_name_and_slug_refusals},
            {"handler_name_and_slug_padding_refused", t_handler_name_and_slug_padding_refused},
            {"handler_content_refusals", t_handler_content_refusals},
            {"handler_content_padding_and_tail_refusals", t_handler_content_padding_and_tail_refusals},
            {"handler_tickets_refusals", t_handler_tickets_refusals},
            {"handler_tickets_padding_and_tail_refusals", t_handler_tickets_padding_and_tail_refusals},
            {"handler_images_refusals", t_handler_images_refusals},
            {"handler_images_padding_refusals", t_handler_images_padding_refusals},
            {"handler_images_length_and_tail_refusals", t_handler_images_length_and_tail_refusals},
            {"handler_removed_unknown_id_emits_nothing", t_handler_removed_unknown_id_emits_nothing})
