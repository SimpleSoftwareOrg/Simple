#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/cal/tests/cal_bench.h"

enum { TAIL_BUF_CAP = 16000 };

static unsigned char tail_buf[TAIL_BUF_CAP];
static venue_calendar_content_state preset_holder;
static venue_calendar_calendar old_snapshot;

static bool open_seeded(void) {
    calendar_put_event core = bench_core(1, 1796414400, 1796443200, 1);
    return cal_bench_open() && bench_seed_brand(1) && bench_seed_event(&core);
}

static evtest_rc send_content(unsigned number, const char *djs, const char *desc_en, uint16_t cut_fields) {
    calendar_put_content head = {0};
    bench_span tail;
    uint32_t djs_len = (uint32_t)strlen(djs);
    uint32_t desc_len = (uint32_t)strlen(desc_en);
    cal_bench_id(head.event_id, number);
    head.djs_bytes = (uint16_t)djs_len;
    head.description_en_bytes = (uint16_t)desc_len;
    head.cut_fields = cut_fields;
    memcpy(tail_buf, djs, djs_len);
    memcpy(tail_buf + djs_len, desc_en, desc_len);
    tail = (bench_span){tail_buf, djs_len + desc_len};
    return cal_bench_send(CALENDAR_PUT_CONTENT, &head, sizeof head, &tail);
}

static calendar_ticket_row good_ticket(int64_t price, uint8_t couple, const char *name_en) {
    calendar_ticket_row row = {.price = price, .per_couple = couple};
    size_t length = strlen(name_en);
    row.en_len = (uint8_t)length;
    memcpy(row.name_en, name_en, length);
    return row;
}

static calendar_image_row good_image(uint16_t order, const char *variant, const char *url) {
    calendar_image_row row = {.order = order};
    size_t var_len = strlen(variant);
    size_t url_len = strlen(url);
    row.var_len = (uint8_t)var_len;
    row.url_len = (uint16_t)url_len;
    memcpy(row.variant, variant, var_len);
    memcpy(row.url, url, url_len);
    return row;
}

static void t_put_content_tickets_and_images_emit_facts_and_are_idempotent(ctest_t *test) {
    calendar_put_tickets tick_head = {.count = 1, .cut = 1};
    static calendar_ticket_row ticket;
    calendar_put_images img_head = {.count = 1, .cut = 1};
    static calendar_image_row image;
    bench_span tick_tail = {&ticket, sizeof ticket};
    bench_span img_tail = {&image, sizeof image};
    uint8_t event_id[16];
    ticket = good_ticket(1500, 0, "Early bird");
    image = good_image(1, "portrait", "https://media.club.example/e/p.jpg");
    cal_bench_id(event_id, 1);
    cal_bench_id(tick_head.event_id, 1);
    cal_bench_id(img_head.event_id, 1);
    CHECK(test, open_seeded());
    CHECK_EQ_I64(test, send_content(1, "DJ One\nDJ Two", "A night out", 0x02), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_CONTENT_SET));
    CHECK_EQ_I64(test, send_content(1, "DJ One\nDJ Two", "A night out", 0x02), EVTEST_OK);
    CHECK_EQ_U64(test, cal_bench_outputs(), 0);
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_TICKETS, &tick_head, sizeof tick_head, &tick_tail), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_TICKETS_SET));
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_TICKETS, &tick_head, sizeof tick_head, &tick_tail), EVTEST_OK);
    CHECK_EQ_U64(test, cal_bench_outputs(), 0);
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_IMAGES, &img_head, sizeof img_head, &img_tail), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_IMAGES_SET));
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_IMAGES, &img_head, sizeof img_head, &img_tail), EVTEST_OK);
    CHECK_EQ_U64(test, cal_bench_outputs(), 0);
    CHECK_EQ_U64(test, venue_calendar_content_cut(cal_bench_content(), event_id), 2u | 128u | 256u);
}

static void t_drop_event_removes_content_slot(ctest_t *test) {
    uint8_t event_id[16];
    cal_bench_id(event_id, 1);
    CHECK(test, open_seeded());
    CHECK_EQ_I64(test, send_content(1, "DJ One", "Desc", 1), EVTEST_OK);
    CHECK(test, venue_calendar_content_of(cal_bench_content(), event_id) != NULL);
    CHECK_EQ_I64(test, cal_bench_drop_event(1), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_REMOVED));
    CHECK(test, venue_calendar_content_of(cal_bench_content(), event_id) == NULL);
    CHECK_EQ_U64(test, cal_bench_content()->n_entries, 0);
}

static void t_invalid_content_djs_and_cut_bits_are_rejected(ctest_t *test) {
    uint8_t event_id[16];
    char long_dj[66];
    cal_bench_id(event_id, 1);
    memset(long_dj, 'a', 65);
    long_dj[65] = '\0';
    CHECK(test, open_seeded());
    CHECK_EQ_I64(test, send_content(1, "DJ", "Desc", 128), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, event_id));
    CHECK_EQ_I64(test, send_content(1, "\xff", "Desc", 0), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, event_id));
    CHECK_EQ_I64(test, send_content(1, long_dj, "Desc", 0), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, event_id));
    CHECK_EQ_I64(test, send_content(1, "a\nb\nc\nd\ne\nf\ng\nh\ni\nj\nk\nl\nm\nn\no\np\nq", "Desc", 0), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, event_id));
}

static void t_invalid_tickets_and_images_are_rejected(ctest_t *test) {
    calendar_put_tickets tick_head = {.count = 1};
    static calendar_ticket_row bad_ticket;
    calendar_put_images img_head = {.count = 1};
    static calendar_image_row bad_img;
    static calendar_image_row http_img;
    static calendar_image_row ctl_img;
    bench_span tick_tail = {&bad_ticket, sizeof bad_ticket};
    bench_span bad_var_tail = {&bad_img, sizeof bad_img};
    bench_span http_tail = {&http_img, sizeof http_img};
    bench_span ctl_tail = {&ctl_img, sizeof ctl_img};
    uint8_t event_id[16];
    bad_ticket = good_ticket(-5, 0, "Bad");
    bad_img = good_image(0, "BAD", "https://media.club.example/a.jpg");
    http_img = good_image(0, "portrait", "http://media.club.example/a.jpg");
    ctl_img = good_image(0, "portrait", "https://media.club.example/a b.jpg");
    cal_bench_id(event_id, 1);
    cal_bench_id(tick_head.event_id, 1);
    cal_bench_id(img_head.event_id, 1);
    CHECK(test, open_seeded());
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_TICKETS, &tick_head, sizeof tick_head, &tick_tail), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, event_id));
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_IMAGES, &img_head, sizeof img_head, &bad_var_tail), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, event_id));
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_IMAGES, &img_head, sizeof img_head, &http_tail), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, event_id));
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_IMAGES, &img_head, sizeof img_head, &ctl_tail), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, event_id));
}

static void t_full_content_store_rejects_new_event_with_full(ctest_t *test) {
    uint8_t extra_id[16];
    memset(&preset_holder, 0, sizeof preset_holder);
    for (uint32_t idx = 0; idx < VENUE_CALENDAR_CONTENT_ROWS; idx++) {
        cal_bench_id(preset_holder.content.entries[idx].event_id, idx + 10u);
        preset_holder.content.entries[idx].used = 1u;
    }
    preset_holder.content.n_entries = VENUE_CALENDAR_CONTENT_ROWS;
    cal_bench_id(extra_id, 1);
    CHECK(test, open_seeded());
    CHECK(test, cal_bench_preset_content(&preset_holder.content));
    CHECK_EQ_I64(test, send_content(1, "DJ", "Desc", 0), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_FULL, extra_id));
    CHECK_EQ_I64(test, send_content(10, "DJ", "Desc", 0), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_CONTENT_SET));
}

static bool seed_legacy_log(void) {
    calendar_put_event core = bench_core(7, 1796414400, 1796443200, 1);
    if (!cal_bench_open() || !bench_seed_brand(1) || !bench_seed_event(&core)) return false;
    if (!bench_seed_text(CALENDAR_EVENT_NAMED, 7, "Legacy Night")) return false;
    if (!bench_seed_text(CALENDAR_EVENT_SLUGGED, 7, "legacy-night")) return false;
    return bench_seed_series(3, "Legacy Series") && bench_seed_event_series(7, 3);
}

static void t_old_log_without_content_replays_to_identical_calendar(ctest_t *test) {
    CHECK(test, seed_legacy_log());
    memcpy(&old_snapshot, bench_calendar(), sizeof old_snapshot);
    CHECK_EQ_U64(test, cal_bench_content()->n_entries, 0);
    CHECK(test, seed_legacy_log());
    CHECK_EQ_MEM(test, bench_calendar(), sizeof old_snapshot, &old_snapshot, sizeof old_snapshot);
    CHECK_EQ_U64(test, cal_bench_content()->n_entries, 0);
}

static void t_empty_put_content_clears_texts_and_is_idempotent(ctest_t *test) {
    calendar_put_content empty = {0};
    const venue_calendar_content_entry *entry;
    cal_bench_id(empty.event_id, 1);
    CHECK(test, open_seeded());
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_CONTENT, &empty, sizeof empty, NULL), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_CONTENT_SET));
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_CONTENT, &empty, sizeof empty, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, cal_bench_outputs(), 0);
    CHECK_EQ_I64(test, send_content(1, "DJ One", "A night out", 2), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_CONTENT_SET));
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_CONTENT, &empty, sizeof empty, NULL), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_CONTENT_SET));
    entry = venue_calendar_content_of(cal_bench_content(), empty.event_id);
    CHECK(test, entry != NULL && entry->has_content == 1u);
    CHECK_EQ_U64(test, entry->djs_bytes, 0);
    CHECK_EQ_U64(test, entry->description_en_bytes, 0);
    CHECK_EQ_U64(test, venue_calendar_content_cut(cal_bench_content(), empty.event_id), 0);
}

static void t_empty_put_tickets_clears_rows_and_is_idempotent(ctest_t *test) {
    calendar_put_tickets empty = {0};
    calendar_put_tickets filled = {.count = 1, .cut = 1};
    static calendar_ticket_row ticket;
    bench_span tail = {&ticket, sizeof ticket};
    const venue_calendar_content_entry *entry;
    ticket = good_ticket(1500, 0, "Early bird");
    cal_bench_id(empty.event_id, 1);
    cal_bench_id(filled.event_id, 1);
    CHECK(test, open_seeded());
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_TICKETS, &empty, sizeof empty, NULL), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_TICKETS_SET));
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_TICKETS, &empty, sizeof empty, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, cal_bench_outputs(), 0);
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_TICKETS, &filled, sizeof filled, &tail), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_TICKETS_SET));
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_TICKETS, &empty, sizeof empty, NULL), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_TICKETS_SET));
    entry = venue_calendar_content_of(cal_bench_content(), empty.event_id);
    CHECK(test, entry != NULL && entry->has_tickets == 1u);
    CHECK_EQ_U64(test, entry->tickets_count, 0);
    CHECK_EQ_U64(test, venue_calendar_content_cut(cal_bench_content(), empty.event_id), 0);
}

static void t_empty_put_images_clears_rows_and_is_idempotent(ctest_t *test) {
    calendar_put_images empty = {0};
    calendar_put_images filled = {.count = 1, .cut = 1};
    static calendar_image_row image;
    bench_span tail = {&image, sizeof image};
    const venue_calendar_content_entry *entry;
    image = good_image(1, "portrait", "https://media.club.example/e/p.jpg");
    cal_bench_id(empty.event_id, 1);
    cal_bench_id(filled.event_id, 1);
    CHECK(test, open_seeded());
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_IMAGES, &empty, sizeof empty, NULL), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_IMAGES_SET));
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_IMAGES, &empty, sizeof empty, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, cal_bench_outputs(), 0);
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_IMAGES, &filled, sizeof filled, &tail), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_IMAGES_SET));
    CHECK_EQ_I64(test, cal_bench_send(CALENDAR_PUT_IMAGES, &empty, sizeof empty, NULL), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_IMAGES_SET));
    entry = venue_calendar_content_of(cal_bench_content(), empty.event_id);
    CHECK(test, entry != NULL && entry->has_images == 1u);
    CHECK_EQ_U64(test, entry->images_count, 0);
    CHECK_EQ_U64(test, venue_calendar_content_cut(cal_bench_content(), empty.event_id), 0);
}

CTEST_SUITE("cal_content",
            {"put_content_tickets_and_images_emit_facts_and_are_idempotent",
             t_put_content_tickets_and_images_emit_facts_and_are_idempotent},
            {"empty_put_content_clears_texts_and_is_idempotent",
             t_empty_put_content_clears_texts_and_is_idempotent},
            {"empty_put_tickets_clears_rows_and_is_idempotent",
             t_empty_put_tickets_clears_rows_and_is_idempotent},
            {"empty_put_images_clears_rows_and_is_idempotent",
             t_empty_put_images_clears_rows_and_is_idempotent},
            {"drop_event_removes_content_slot", t_drop_event_removes_content_slot},
            {"invalid_content_djs_and_cut_bits_are_rejected", t_invalid_content_djs_and_cut_bits_are_rejected},
            {"invalid_tickets_and_images_are_rejected", t_invalid_tickets_and_images_are_rejected},
            {"full_content_store_rejects_new_event_with_full", t_full_content_store_rejects_new_event_with_full},
            {"old_log_without_content_replays_to_identical_calendar",
             t_old_log_without_content_replays_to_identical_calendar})
