#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { CONTENT_PAYLOAD_CAP = 16000 };

static unsigned char content_buf[CONTENT_PAYLOAD_CAP];

static evcat_validity judge_buf(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, content_buf, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, content_buf, length);
}

static calendar_event_content_set max_content(void) {
    return (calendar_event_content_set){
        .djs_bytes = 1024,
        .description_en_bytes = 4096,
        .description_bg_bytes = 8192,
        .short_description_en_bytes = 512,
        .short_description_bg_bytes = 1024,
        .dress_code_bytes = 256,
        .dress_code_bg_bytes = 512,
        .cut_fields = 127,
    };
}

static void t_new_kinds_are_appended_at_4121_to_4126(ctest_t *test) {
    CHECK_EQ_U64(test, CALENDAR_PUT_CONTENT, 4121);
    CHECK_EQ_U64(test, CALENDAR_EVENT_CONTENT_SET, 4122);
    CHECK_EQ_U64(test, CALENDAR_PUT_TICKETS, 4123);
    CHECK_EQ_U64(test, CALENDAR_EVENT_TICKETS_SET, 4124);
    CHECK_EQ_U64(test, CALENDAR_PUT_IMAGES, 4125);
    CHECK_EQ_U64(test, CALENDAR_EVENT_IMAGES_SET, 4126);
    CHECK_EQ_U64(test, CALENDAR_CONTENT_ANSWERED, 4127);
    CHECK_EQ_U64(test, CALENDAR_ENTRIES, 32);
    CHECK_EQ_U64(test, CALENDAR_CONTENT_TAIL_MAX, 15616);
    CHECK_EQ_U64(test, CALENDAR_TICKETS_TAIL_MAX, 3328);
    CHECK_EQ_U64(test, CALENDAR_IMAGES_TAIL_MAX, 4736);
}

static void t_content_bounds_and_cut_fields_are_enforced_on_fact(ctest_t *test) {
    calendar_event_content_set fact = max_content();
    memset(content_buf, 0, sizeof content_buf);
    memcpy(content_buf, &fact, sizeof fact);
    CHECK_EQ_I64(test, judge_buf(&calendar_event_content_set_entry, 40u + 15616u), EVCAT_VALID);
    fact.cut_fields = 128;
    memcpy(content_buf, &fact, sizeof fact);
    CHECK_EQ_I64(test, judge_buf(&calendar_event_content_set_entry, 40u + 15616u), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_buf(&calendar_put_content_entry, 40u + 15616u), EVCAT_VALID);
    fact = max_content();
    fact.djs_bytes = 1025;
    memcpy(content_buf, &fact, sizeof fact);
    CHECK_EQ_I64(test, judge_buf(&calendar_event_content_set_entry, 40u + 15617u), EVCAT_LONG);
    fact = max_content();
    fact.reserved[7] = 1;
    memcpy(content_buf, &fact, sizeof fact);
    CHECK_EQ_I64(test, judge_buf(&calendar_event_content_set_entry, 40u + 15616u), EVCAT_NOT_ZERO);
}

static void t_tickets_bounds_and_records_are_enforced_on_fact(ctest_t *test) {
    calendar_event_tickets_set head = {.count = 1, .cut = 1};
    calendar_ticket_row row = {.price = 0, .per_couple = 1, .en_len = 64, .bg_len = 128};
    memset(content_buf, 0, sizeof content_buf);
    memcpy(content_buf, &head, sizeof head);
    memcpy(content_buf + sizeof head, &row, sizeof row);
    CHECK_EQ_I64(test, judge_buf(&calendar_event_tickets_set_entry, 24u + 208u), EVCAT_VALID);
    row.price = -1;
    memcpy(content_buf + sizeof head, &row, sizeof row);
    CHECK_EQ_I64(test, judge_buf(&calendar_event_tickets_set_entry, 24u + 208u), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_buf(&calendar_put_tickets_entry, 24u + 208u), EVCAT_VALID);
    row.price = 100;
    row.per_couple = 2;
    memcpy(content_buf + sizeof head, &row, sizeof row);
    CHECK_EQ_I64(test, judge_buf(&calendar_event_tickets_set_entry, 24u + 208u), EVCAT_OUT_OF_RANGE);
    head.count = 17;
    memcpy(content_buf, &head, sizeof head);
    CHECK_EQ_I64(test, judge_buf(&calendar_event_tickets_set_entry, 24u + 17u * 208u), EVCAT_LONG);
}

static void t_images_bounds_and_records_are_enforced_on_fact(ctest_t *test) {
    calendar_event_images_set head = {.count = 1, .cut = 1};
    calendar_image_row row = {.order = 65535, .var_len = 32, .url_len = 256};
    memset(content_buf, 0, sizeof content_buf);
    memcpy(content_buf, &head, sizeof head);
    memcpy(content_buf + sizeof head, &row, sizeof row);
    CHECK_EQ_I64(test, judge_buf(&calendar_event_images_set_entry, 24u + 296u), EVCAT_VALID);
    row.var_len = 0;
    memcpy(content_buf + sizeof head, &row, sizeof row);
    CHECK_EQ_I64(test, judge_buf(&calendar_event_images_set_entry, 24u + 296u), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_buf(&calendar_put_images_entry, 24u + 296u), EVCAT_VALID);
    row.var_len = 8;
    row.url_len = 8;
    memcpy(content_buf + sizeof head, &row, sizeof row);
    CHECK_EQ_I64(test, judge_buf(&calendar_event_images_set_entry, 24u + 296u), EVCAT_OUT_OF_RANGE);
    head.count = 16;
    row.url_len = 256;
    memcpy(content_buf, &head, sizeof head);
    for (uint8_t idx = 0; idx < 16; idx++) memcpy(content_buf + sizeof head + (size_t)idx * 296u, &row, sizeof row);
    CHECK_EQ_I64(test, judge_buf(&calendar_event_images_set_entry, 24u + 16u * 296u), EVCAT_VALID);
}

static void t_cut_mask_bits_match_the_design_note(ctest_t *test) {
    CHECK_EQ_U64(test, CALENDAR_CUT_DJS, 1);
    CHECK_EQ_U64(test, CALENDAR_CUT_DESCRIPTION_EN, 2);
    CHECK_EQ_U64(test, CALENDAR_CUT_DESCRIPTION_BG, 4);
    CHECK_EQ_U64(test, CALENDAR_CUT_SHORT_DESCRIPTION_EN, 8);
    CHECK_EQ_U64(test, CALENDAR_CUT_SHORT_DESCRIPTION_BG, 16);
    CHECK_EQ_U64(test, CALENDAR_CUT_DRESS_CODE, 32);
    CHECK_EQ_U64(test, CALENDAR_CUT_DRESS_CODE_BG, 64);
    CHECK_EQ_U64(test, CALENDAR_CUT_TICKETS, 128);
    CHECK_EQ_U64(test, CALENDAR_CUT_IMAGES, 256);
}

static evcat_validity judge_answered(const calendar_content_answered *record, uint32_t length) {
    memset(content_buf, 0, sizeof content_buf);
    memcpy(content_buf, record, sizeof *record);
    return judge_buf(&calendar_content_answered_entry, length);
}

static void t_content_answered_bounds_and_prefix_are_enforced(ctest_t *test) {
    calendar_content_answered record = {
        .call = {.ticket = {.conn = 1, .person = 2, .tool = 3, .caller = 1},
                 .starts = 4, .address = {.system = 1, .slot = 1}},
        .outcome = 1,
    };
    CHECK_EQ_U64(test, calendar_content_answered_entry.fixed_bytes, 56);
    CHECK_EQ_U64(test, calendar_content_answered_entry.tail_max_bytes, 4096);
    CHECK_EQ_I64(test, calendar_content_answered_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, judge_answered(&record, 56u), EVCAT_VALID);
    record.outcome = 0;
    CHECK_EQ_I64(test, judge_answered(&record, 56u), EVCAT_OUT_OF_RANGE);
    record.outcome = 4;
    CHECK_EQ_I64(test, judge_answered(&record, 56u), EVCAT_OUT_OF_RANGE);
    record.outcome = 2;
    record.text_bytes = 5;
    CHECK_EQ_I64(test, judge_answered(&record, 56u), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge_answered(&record, 61u), EVCAT_VALID);
    record.reserved[4] = 1;
    CHECK_EQ_I64(test, judge_answered(&record, 61u), EVCAT_NOT_ZERO);
    record.reserved[4] = 0;
    record.call.ticket.tool = 160;
    CHECK_EQ_I64(test, judge_answered(&record, 61u), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("calendar_content",
            {"new_kinds_are_appended_at_4121_to_4126", t_new_kinds_are_appended_at_4121_to_4126},
            {"content_bounds_and_cut_fields_are_enforced_on_fact", t_content_bounds_and_cut_fields_are_enforced_on_fact},
            {"tickets_bounds_and_records_are_enforced_on_fact", t_tickets_bounds_and_records_are_enforced_on_fact},
            {"images_bounds_and_records_are_enforced_on_fact", t_images_bounds_and_records_are_enforced_on_fact},
            {"cut_mask_bits_match_the_design_note", t_cut_mask_bits_match_the_design_note},
            {"content_answered_bounds_and_prefix_are_enforced", t_content_answered_bounds_and_prefix_are_enforced})
