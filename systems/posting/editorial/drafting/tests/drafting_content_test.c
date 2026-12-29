#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

static void set_image(calendar_image_row *row, uint16_t order, const char *variant, const char *url) {
    memset(row, 0, sizeof *row);
    row->order = order;
    row->var_len = (uint8_t)strlen(variant);
    row->url_len = (uint16_t)strlen(url);
    memcpy(row->variant, variant, row->var_len);
    memcpy(row->url, url, row->url_len);
}

typedef struct ticket_spec {
    int64_t price;
    const char *en_name;
    const char *bg_name;
    uint8_t couple;
    uint8_t pad[7];
} ticket_spec;

static void set_ticket(calendar_ticket_row *row, const ticket_spec *spec) {
    memset(row, 0, sizeof *row);
    row->price = spec->price;
    row->per_couple = spec->couple;
    row->en_len = (uint8_t)strlen(spec->en_name);
    row->bg_len = (uint8_t)strlen(spec->bg_name);
    memcpy(row->name_en, spec->en_name, row->en_len);
    memcpy(row->name_bg, spec->bg_name, row->bg_len);
}

static char copy_buf[EDITORIAL_TEXT_MAX + 1u];

static const char *copy_text(const char *src, uint32_t len) {
    uint32_t safe = len <= EDITORIAL_TEXT_MAX ? len : EDITORIAL_TEXT_MAX;
    memset(copy_buf, 0, sizeof copy_buf);
    if (safe > 0 && src != NULL) memcpy(copy_buf, src, safe);
    return copy_buf;
}

static void seed_rich_event(calendar_event_set *event) {
    drafting_bench_route route_en = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                     .enabled = 1, .lang = "en"};
    drafting_bench_route route_bg = {.route_id = 2, .channel = 2, .brand = 1, .kind_mask = 1,
                                     .enabled = 1, .lang = "bg"};
    drafting_bench_content content = {.djs = "DJ North\nDJ South", .description_en = "Full EN",
                                      .description_bg = "Full BG", .short_en = "Short EN",
                                      .short_bg = "Short BG", .dress_en = "Dark",
                                      .dress_bg = "Cherno"};
    ticket_spec guest = {.price = 0, .en_name = "Guest", .bg_name = "Gost", .couple = 0};
    ticket_spec table = {.price = 1550, .en_name = "Table", .bg_name = "Masa", .couple = 1};
    static calendar_ticket_row tickets[2];
    static calendar_image_row images[5];
    set_ticket(&tickets[0], &guest);
    set_ticket(&tickets[1], &table);
    set_image(&images[0], 30, "third", "https://media.club.example/e/3.jpg");
    set_image(&images[1], 10, "portrait", "https://media.club.example/e/1.jpg");
    set_image(&images[2], 50, "fifth", "https://media.club.example/e/5.jpg");
    set_image(&images[3], 20, "square", "https://media.club.example/e/2.jpg");
    set_image(&images[4], 40, "fourth", "https://media.club.example/e/4.jpg");
    (void)drafting_bench_enable_channel(1, 1, "one");
    (void)drafting_bench_enable_channel(2, 1, "two");
    (void)drafting_bench_set_route(&route_en);
    (void)drafting_bench_set_route(&route_bg);
    (void)drafting_bench_put_name(event->event_id, "Lantern Night");
    (void)drafting_bench_put_content(event->event_id, &content);
    (void)drafting_bench_put_tickets(event->event_id, tickets, 2, 0);
    (void)drafting_bench_put_images(event->event_id, images, 5, 0);
}

static void check_en_draft(ctest_t *test, const drafting_bench_draft_view *view) {
    const char *text = copy_text(view->text, view->text_len);
    CHECK(test, strstr(text, "Short EN") != NULL && strstr(text, "Full EN") != NULL);
    CHECK(test, strstr(text, "DJ North, DJ South") != NULL && strstr(text, "Dress code: Dark") != NULL);
    CHECK(test, strstr(text, "Guest: free") != NULL && strstr(text, "Table: 15.50 EUR (per couple)") != NULL);
    CHECK(test, strstr(text, "https://") == NULL);
    CHECK_EQ_U64(test, view->req.image_count, 4);
    CHECK_EQ_STR(test, view->req.images, "portrait");
    CHECK_EQ_STR(test, view->req.images + 32, "square");
    CHECK_EQ_STR(test, view->req.images + 64, "third");
    CHECK_EQ_STR(test, view->req.images + 96, "fourth");
}

static void check_bg_draft(ctest_t *test, const drafting_bench_draft_view *view) {
    const char *text = copy_text(view->text, view->text_len);
    CHECK(test, strstr(text, "Short BG") != NULL && strstr(text, "Full BG") != NULL);
    CHECK(test, strstr(text, "Dress code: Cherno") != NULL && strstr(text, "Masa: 15.50 EUR") != NULL);
    CHECK(test, strstr(text, "Full EN") == NULL);
}

static void t_text_assembles_fields_per_language_and_omits_image_urls(ctest_t *test) {
    static drafting_bench_draft_view en_view;
    static drafting_bench_draft_view bg_view;
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    drafting_bench_event_id(event.event_id, 10);
    CHECK(test, drafting_bench_open());
    seed_rich_event(&event);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK(test, drafting_bench_read_draft(EDITORIAL_DRAFT_WANTED, 0, &en_view));
    check_en_draft(test, &en_view);
    CHECK(test, drafting_bench_read_draft(EDITORIAL_DRAFT_WANTED, 1, &bg_view));
    check_bg_draft(test, &bg_view);
}

static void t_cut_marks_preserved_even_past_8192_bytes(ctest_t *test) {
    static drafting_event event;
    static draft_form_room room;
    static draft_form_draft draft;
    memset(&event, 0, sizeof event);
    event.has_content = 1u;
    event.has_images = 1u;
    event.images_cut = 1u;
    event.cut_fields = 5u;
    event.description_bg_bytes = 8192u;
    memset(event.description_bg, 'a', 8192u);
    CHECK_EQ_U64(test, drafting_build(&event, drafting_bench_aim(1, "bg"), &room, &draft), DRAFT_FORM_READY);
    CHECK_EQ_U64(test, draft.text_bytes, 8192);
    CHECK(test, strstr(room.text, "Cut: djs, description_bg, images") != NULL);
    CHECK_EQ_U64(test, drafting_event_cut_mask(&event), 261);
    CHECK_EQ_U64(test, drafting_cut_mask_for_lang(&event, "en"), 257);
}

static void t_post_id_is_deterministic_per_event_channel_and_lang(ctest_t *test) {
    uint8_t event_id[16];
    uint8_t first[16];
    uint8_t same[16];
    uint8_t other_chan[16];
    uint8_t other_lang[16];
    drafting_bench_event_id(event_id, 42);
    CHECK(test, drafting_post_id(event_id, 1, "en", first));
    CHECK(test, drafting_post_id(event_id, 1, "en", same));
    CHECK(test, drafting_post_id(event_id, 2, "en", other_chan));
    CHECK(test, drafting_post_id(event_id, 1, "bg", other_lang));
    CHECK_EQ_MEM(test, first, 16, same, 16);
    CHECK(test, memcmp(first, other_chan, 16) != 0);
    CHECK(test, memcmp(first, other_lang, 16) != 0);
    CHECK(test, !drafting_post_id(event_id, 0, "en", first));
    CHECK(test, !drafting_post_id(event_id, 17, "en", first));
    CHECK(test, !drafting_post_id(event_id, 1, "EN", first));
}

static void t_used_fields_follows_language_tickets_and_images(ctest_t *test) {
    static drafting_event event;
    memset(&event, 0, sizeof event);
    event.has_content = 1u;
    event.djs_bytes = 4u;
    event.description_en_bytes = 10u;
    event.dress_code_bg_bytes = 6u;
    event.has_tickets = 1u;
    event.tickets_count = 1u;
    CHECK_EQ_U64(test, drafting_used_fields(&event, drafting_bench_aim(1, "en"), 0), 131);
    CHECK_EQ_U64(test, drafting_used_fields(&event, drafting_bench_aim(1, "en"), 1), 387);
    CHECK_EQ_U64(test, drafting_used_fields(&event, drafting_bench_aim(1, "bg"), 0), 193);
    CHECK_EQ_U64(test, drafting_used_fields(&event, drafting_bench_aim(1, "bg"), 2), 449);
}

static void t_shown_cuts_are_the_cut_fields_of_the_text(ctest_t *test) {
    static drafting_event event;
    static const uint16_t stored = 1u;
    draft_form_aim aim = drafting_bench_aim(1, "en");
    memset(&event, 0, sizeof event);
    event.has_content = 1u;
    event.has_images = 1u;
    event.images_cut = 1u;
    event.cut_fields = 5u;
    CHECK_EQ_U64(test, drafting_shown_cuts(NULL, aim, 1u, NULL), 0);
    CHECK_EQ_U64(test, drafting_shown_cuts(&event, aim, 1u, &stored), 1);
    CHECK_EQ_U64(test, drafting_shown_cuts(&event, aim, 1u, NULL),
                 drafting_has_field_lengths(&event) ? drafting_event_cut_mask(&event) & drafting_used_fields(&event, aim, 1u)
                                                    : drafting_cut_mask_for_lang(&event, "en"));
    event.djs_bytes = 4u;
    CHECK(test, drafting_has_field_lengths(&event));
    CHECK_EQ_U64(test, drafting_shown_cuts(&event, aim, 1u, NULL), 257);
    CHECK_EQ_U64(test, drafting_shown_cuts(&event, aim, 0u, NULL), 1);
}

CTEST_SUITE("drafting_content",
            {"shown_cuts_are_the_cut_fields_of_the_text", t_shown_cuts_are_the_cut_fields_of_the_text},
            {"text_assembles_fields_per_language_and_omits_image_urls",
             t_text_assembles_fields_per_language_and_omits_image_urls},
            {"cut_marks_preserved_even_past_8192_bytes", t_cut_marks_preserved_even_past_8192_bytes},
            {"post_id_is_deterministic_per_event_channel_and_lang",
             t_post_id_is_deterministic_per_event_channel_and_lang},
            {"used_fields_follows_language_tickets_and_images",
             t_used_fields_follows_language_tickets_and_images})
