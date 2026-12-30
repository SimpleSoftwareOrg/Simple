#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"

enum { PAYLOAD_CAP = 16000 };

static venue_calendar_content_state holder;
static unsigned char payload[PAYLOAD_CAP];

static void make_id(uint8_t out[16], uint32_t tag) {
    memset(out, 0, 16);
    out[0] = 0xAA;
    out[14] = (uint8_t)((tag >> 8) & UINT8_MAX);
    out[15] = (uint8_t)(tag & UINT8_MAX);
}

static void fold_event(uint16_t kind, uint32_t length) {
    const ev_selector *selector = &venue_calendar_content_module.selectors[0];
    ev_head head = {.len = length, .kind = kind};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind != kind) continue;
        selector->folds[index].fold(&holder.content, &head, payload);
        return;
    }
}

static void seed_content(uint32_t tag, const char *djs, const char *desc_en, uint16_t cut_fields) {
    calendar_event_content_set head = {0};
    uint32_t djs_len = (uint32_t)strlen(djs);
    uint32_t desc_len = (uint32_t)strlen(desc_en);
    make_id(head.event_id, tag);
    head.djs_bytes = (uint16_t)djs_len;
    head.description_en_bytes = (uint16_t)desc_len;
    head.cut_fields = cut_fields;
    memset(payload, 0, sizeof payload);
    memcpy(payload, &head, sizeof head);
    memcpy(payload + sizeof head, djs, djs_len);
    memcpy(payload + sizeof head + djs_len, desc_en, desc_len);
    fold_event(CALENDAR_EVENT_CONTENT_SET, (uint32_t)sizeof head + djs_len + desc_len);
}

static void seed_tickets(uint8_t tag, uint8_t cut) {
    calendar_event_tickets_set head = {.count = 2, .cut = cut};
    calendar_ticket_row rows[2] = {0};
    make_id(head.event_id, tag);
    rows[0].price = 1500;
    rows[0].en_len = 5;
    memcpy(rows[0].name_en, "Early", 5);
    rows[1].price = 3000;
    rows[1].per_couple = 1;
    rows[1].en_len = 6;
    memcpy(rows[1].name_en, "Couple", 6);
    memset(payload, 0, sizeof payload);
    memcpy(payload, &head, sizeof head);
    memcpy(payload + sizeof head, rows, sizeof rows);
    fold_event(CALENDAR_EVENT_TICKETS_SET, (uint32_t)(sizeof head + sizeof rows));
}

static void seed_images(uint8_t tag, uint8_t cut) {
    calendar_event_images_set head = {.count = 3, .cut = cut};
    calendar_image_row rows[3] = {0};
    static const char url_a[] = "https://media.club.example/e/a.jpg";
    static const char url_b[] = "https://media.club.example/e/b.jpg";
    static const char url_c[] = "https://media.club.example/e/c.jpg";
    make_id(head.event_id, tag);
    rows[0].order = 20;
    rows[0].var_len = 8;
    memcpy(rows[0].variant, "portrait", 8);
    rows[0].url_len = (uint16_t)(sizeof url_a - 1u);
    memcpy(rows[0].url, url_a, sizeof url_a - 1u);
    rows[1].order = 5;
    rows[1].var_len = 6;
    memcpy(rows[1].variant, "square", 6);
    rows[1].url_len = (uint16_t)(sizeof url_b - 1u);
    memcpy(rows[1].url, url_b, sizeof url_b - 1u);
    rows[2].order = 10;
    rows[2].var_len = 8;
    memcpy(rows[2].variant, "portrait", 8);
    rows[2].url_len = (uint16_t)(sizeof url_c - 1u);
    memcpy(rows[2].url, url_c, sizeof url_c - 1u);
    memset(payload, 0, sizeof payload);
    memcpy(payload, &head, sizeof head);
    memcpy(payload + sizeof head, rows, sizeof rows);
    fold_event(CALENDAR_EVENT_IMAGES_SET, (uint32_t)(sizeof head + sizeof rows));
}

static void t_folds_and_selects_all_content_in_one_read(ctest_t *test) {
    uint8_t event_id[16];
    static core_str_t djs[4];
    static calendar_ticket_row tickets[4];
    static calendar_image_row images[4];
    const venue_calendar_content_entry *entry;
    const calendar_image_row *portrait;
    memset(&holder, 0, sizeof holder);
    make_id(event_id, 1);
    seed_content(1, "DJ Alpha\nDJ Beta", "Full night", 0);
    seed_tickets(1, 0);
    seed_images(1, 0);
    entry = venue_calendar_content_of(&holder.content, event_id);
    CHECK(test, entry != NULL && entry->has_content == 1u);
    CHECK_EQ_U64(test, entry->description_en_bytes, 10);
    CHECK_EQ_U64(test, venue_calendar_content_djs(&holder.content, event_id, djs, 4), 2);
    CHECK_EQ_MEM(test, djs[0].ptr, djs[0].len, "DJ Alpha", 8);
    CHECK_EQ_MEM(test, djs[1].ptr, djs[1].len, "DJ Beta", 7);
    CHECK_EQ_U64(test, venue_calendar_content_tickets(&holder.content, event_id, tickets, 4), 2);
    CHECK_EQ_I64(test, tickets[0].price, 1500);
    CHECK_EQ_U64(test, tickets[1].per_couple, 1);
    CHECK_EQ_U64(test, venue_calendar_content_images(&holder.content, event_id, images, 4), 3);
    CHECK_EQ_U64(test, images[0].order, 5);
    CHECK_EQ_U64(test, images[1].order, 10);
    CHECK_EQ_U64(test, images[2].order, 20);
    portrait = venue_calendar_content_image_by_variant(&holder.content, event_id, "portrait");
    CHECK(test, portrait != NULL && portrait->order == 10);
    CHECK(test, venue_calendar_content_image_by_variant(&holder.content, event_id, "missing") == NULL);
    CHECK_EQ_U64(test, venue_calendar_content_cut(&holder.content, event_id), 0);
}

static void t_cut_mask_combines_texts_tickets_and_images(ctest_t *test) {
    uint8_t event_id[16];
    memset(&holder, 0, sizeof holder);
    make_id(event_id, 2);
    seed_content(2, "Artist", "Text", 0x05);
    seed_tickets(2, 1);
    seed_images(2, 1);
    CHECK_EQ_U64(test, venue_calendar_content_cut(&holder.content, event_id), 0x05u | 128u | 256u);
}

static void t_removing_event_drops_its_content_slot(ctest_t *test) {
    calendar_drop_event drop;
    memset(&holder, 0, sizeof holder);
    make_id(drop.event_id, 3);
    seed_content(3, "Artist", "Text", 1);
    CHECK_EQ_U64(test, holder.content.n_entries, 1);
    memset(payload, 0, sizeof payload);
    memcpy(payload, &drop, sizeof drop);
    fold_event(CALENDAR_EVENT_REMOVED, sizeof drop);
    CHECK_EQ_U64(test, holder.content.n_entries, 0);
    CHECK(test, venue_calendar_content_of(&holder.content, drop.event_id) == NULL);
    CHECK_EQ_U64(test, venue_calendar_content_cut(&holder.content, drop.event_id), 0);
}

static void remove_event(uint32_t tag) {
    calendar_drop_event drop;
    make_id(drop.event_id, tag);
    memcpy(payload, &drop, sizeof drop);
    fold_event(CALENDAR_EVENT_REMOVED, sizeof drop);
}

static bool holds(uint32_t tag) {
    uint8_t event_id[16];
    make_id(event_id, tag);
    return venue_calendar_content_of(&holder.content, event_id) != NULL;
}

static void t_a_full_table_refuses_one_more_and_takes_it_after_a_removal(ctest_t *test) {
    memset(&holder, 0, sizeof holder);
    for (uint32_t slot = 0; slot < VENUE_CALENDAR_CONTENT_ROWS; slot++) seed_content(slot, "DJ", "Desc", 0);
    CHECK_EQ_U64(test, holder.content.n_entries, VENUE_CALENDAR_CONTENT_ROWS);
    CHECK_EQ_U64(test, holder.content.n_unapplied, 0);
    CHECK(test, holds(0) && holds(VENUE_CALENDAR_CONTENT_ROWS - 1));
    seed_content(VENUE_CALENDAR_CONTENT_ROWS, "DJ", "Desc", 0);
    CHECK_EQ_U64(test, holder.content.n_entries, VENUE_CALENDAR_CONTENT_ROWS);
    CHECK_EQ_U64(test, holder.content.n_unapplied, 1);
    CHECK(test, !holds(VENUE_CALENDAR_CONTENT_ROWS));
    remove_event(7);
    CHECK(test, !holds(7) && holds(VENUE_CALENDAR_CONTENT_ROWS - 1));
    seed_content(VENUE_CALENDAR_CONTENT_ROWS, "DJ", "Desc", 0);
    CHECK(test, holds(VENUE_CALENDAR_CONTENT_ROWS));
    CHECK_EQ_U64(test, holder.content.n_entries, VENUE_CALENDAR_CONTENT_ROWS);
}

static void t_null_and_missing_arguments_return_empty_results(ctest_t *test) {
    uint8_t event_id[16] = {9};
    static core_str_t djs[2];
    static calendar_ticket_row tickets[2];
    static calendar_image_row images[2];
    memset(&holder, 0, sizeof holder);
    CHECK(test, venue_calendar_content_of(NULL, event_id) == NULL);
    CHECK(test, venue_calendar_content_of(&holder.content, NULL) == NULL);
    CHECK_EQ_U64(test, venue_calendar_content_djs(&holder.content, event_id, djs, 2), 0);
    CHECK_EQ_U64(test, venue_calendar_content_tickets(&holder.content, event_id, tickets, 2), 0);
    CHECK_EQ_U64(test, venue_calendar_content_images(&holder.content, event_id, images, 2), 0);
    CHECK(test, venue_calendar_content_image_by_variant(&holder.content, event_id, NULL) == NULL);
    CHECK_EQ_U64(test, venue_calendar_content_cut(NULL, event_id), 0);
}

static void t_empty_facts_clear_fields_and_rows(ctest_t *test) {
    calendar_event_content_set empty_content = {0};
    calendar_event_tickets_set empty_tickets = {0};
    calendar_event_images_set empty_images = {0};
    const venue_calendar_content_entry *entry;
    static core_str_t djs[2];
    static calendar_ticket_row tickets[2];
    static calendar_image_row images[2];
    memset(&holder, 0, sizeof holder);
    seed_content(4, "Artist", "Text", 0x05);
    seed_tickets(4, 1);
    seed_images(4, 1);
    make_id(empty_content.event_id, 4);
    make_id(empty_tickets.event_id, 4);
    make_id(empty_images.event_id, 4);
    memset(payload, 0, sizeof payload);
    memcpy(payload, &empty_content, sizeof empty_content);
    fold_event(CALENDAR_EVENT_CONTENT_SET, sizeof empty_content);
    memcpy(payload, &empty_tickets, sizeof empty_tickets);
    fold_event(CALENDAR_EVENT_TICKETS_SET, sizeof empty_tickets);
    memcpy(payload, &empty_images, sizeof empty_images);
    fold_event(CALENDAR_EVENT_IMAGES_SET, sizeof empty_images);
    entry = venue_calendar_content_of(&holder.content, empty_content.event_id);
    CHECK(test, entry != NULL && entry->has_content == 1u && entry->has_tickets == 1u && entry->has_images == 1u);
    CHECK_EQ_U64(test, venue_calendar_content_djs(&holder.content, empty_content.event_id, djs, 2), 0);
    CHECK_EQ_U64(test, venue_calendar_content_tickets(&holder.content, empty_content.event_id, tickets, 2), 0);
    CHECK_EQ_U64(test, venue_calendar_content_images(&holder.content, empty_content.event_id, images, 2), 0);
    CHECK_EQ_U64(test, venue_calendar_content_cut(&holder.content, empty_content.event_id), 0);
}

CTEST_SUITE("venue_calendar_content",
            {"folds_and_selects_all_content_in_one_read", t_folds_and_selects_all_content_in_one_read},
            {"cut_mask_combines_texts_tickets_and_images", t_cut_mask_combines_texts_tickets_and_images},
            {"removing_event_drops_its_content_slot", t_removing_event_drops_its_content_slot},
            {"a_full_table_refuses_one_more_and_takes_it_after_a_removal",
             t_a_full_table_refuses_one_more_and_takes_it_after_a_removal},
            {"empty_facts_clear_fields_and_rows", t_empty_facts_clear_fields_and_rows},
            {"null_and_missing_arguments_return_empty_results", t_null_and_missing_arguments_return_empty_results})
