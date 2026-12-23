#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"

enum { CFORM_START = 1800007200, CFORM_CHANNEL = 3, CFORM_ROOM = 512 };

static posting_content_state cform_state;
static posting_content_view cform_view;
static posting_content_approval cform_approval;
static posting_route_form cform_found;
static pictures_kit_list cform_list;
static _Alignas(8) unsigned char cform_room[CFORM_ROOM];
static const uint8_t cform_pub[EDITORIAL_ID_BYTES] = {5};

static void cform_fold(uint16_t kind, const void *payload, uint32_t len) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = 1800000000000000LL};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&cform_state, &head, payload);
    }
}

static void cform_text(uint16_t kind, const void *fixed, core_str_t text) {
    memcpy(cform_room, fixed, 8);
    memcpy(cform_room + 8, text.ptr, text.len);
    cform_fold(kind, cform_room, (uint32_t)(8u + text.len));
}

static void cform_base(const char *text) {
    editorial_image_base_set base = {0};
    size_t len = strlen(text);
    memcpy(&base.base_bytes, &len, sizeof base.base_bytes);
    cform_text(EDITORIAL_IMAGE_BASE_SET, &base, (core_str_t){text, len});
}

static void cform_prefix(uint8_t channel, const char *text) {
    editorial_image_form_set form = {.channel = channel};
    size_t len = strlen(text);
    memcpy(&form.prefix_bytes, &len, sizeof form.prefix_bytes);
    cform_text(EDITORIAL_IMAGE_FORM_SET, &form, (core_str_t){text, len});
}

static uint32_t cform_unapplied(void) {
    return posting_content_counts_of(&cform_state).unapplied;
}

static void cform_open(ctest_t *test, bool has_event, const char *address) {
    editorial_post_drafted fact = {.post_id = {9}, .event_start_utc = CFORM_START, .revision = 1, .text_bytes = 4,
                                   .channel = CFORM_CHANNEL, .brand = 1, .image_count = 1, .lang = {'e', 'n'}, .images = "square"};
    editorial_pub_due due = {.pub_id = {5}, .post_id = {9}, .revision = 1, .channel = CFORM_CHANNEL, .mode = 1};
    memset(&cform_state, 0, sizeof cform_state);
    pictures_kit_id(fact.event_id, 1, has_event);
    if (has_event) CHECK(test, posting_content_kit_event(&cform_state, fact.event_id, CFORM_START));
    pictures_kit_start(&cform_list, fact.event_id);
    pictures_kit_add(&cform_list, "square", address);
    cform_fold(has_event ? POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET : EDITORIAL_POST_IMAGES_SET, cform_list.bytes, cform_list.len);
    CHECK(test, posting_content_kit_post(&cform_state, &fact, "Text"));
    cform_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    cform_base("https://media.example.test/in");
}

static bool cform_counted(uint8_t ready) {
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {9};
    posting_content_pictures count;
    if (!posting_content_picture_count(&cform_state, post_id, &count) || count.named != 1 || count.ready != ready) return false;
    if (!posting_content_approval_of(&cform_state, post_id, &cform_approval)) return false;
    return (cform_approval.pictures_why == 0) == (ready == 1);
}

static bool cform_sent(const char *address) {
    const posting_content_image *image = &cform_view.images[0];
    if (!posting_content_lookup(&cform_state, cform_pub, &cform_view) || !cform_counted(image->has_url)) return false;
    if (address == NULL) return image->has_url == 0 && image->url_len == 0;
    return image->has_url == 1 && image->url_len == strlen(address) && memcmp(image->url, address, image->url_len) == 0;
}

static void t_the_prefix_of_the_channel_is_in_the_address(ctest_t *test) {
    cform_open(test, true, "https://media.example.test/in/a.webp");
    CHECK(test, cform_sent("https://media.example.test/in/a.webp"));
    cform_prefix(2, "other/");
    CHECK(test, cform_sent("https://media.example.test/in/a.webp"));
    cform_prefix(CFORM_CHANNEL, "as=jpeg/");
    CHECK(test, cform_sent("https://media.example.test/in/as=jpeg/a.webp"));
    cform_base("https://media.example.test/in/");
    CHECK(test, cform_sent("https://media.example.test/in/as=jpeg/a.webp"));
    cform_base("https://media.example.test/other");
    CHECK(test, cform_sent(NULL));
    cform_base("https://media.example.test/in");
    cform_prefix(CFORM_CHANNEL, "");
    CHECK(test, cform_sent("https://media.example.test/in/a.webp"));
    CHECK_EQ_U64(test, cform_unapplied(), 0);
}

static void t_a_star_and_an_older_star_are_both_folded(ctest_t *test) {
    cform_open(test, true, "https://media.example.test/in/b/a.webp");
    cform_prefix(CFORM_CHANNEL, "a*b/");
    CHECK(test, cform_sent("https://media.example.test/in/a*b/b/a.webp"));
    cform_prefix(CFORM_CHANNEL, "jpeg/*.jpeg");
    CHECK(test, cform_sent("https://media.example.test/in/jpeg/b/a.webp.jpeg"));
    CHECK_EQ_U64(test, cform_unapplied(), 0);
    cform_prefix(CFORM_CHANNEL, "jpeg/*.webp");
    cform_prefix(CFORM_CHANNEL, "*.jpeg");
    CHECK_EQ_U64(test, cform_unapplied(), 2);
    CHECK(test, cform_sent("https://media.example.test/in/jpeg/b/a.webp.jpeg"));
}

static void t_finished_files_stay_as_stored(ctest_t *test) {
    cform_open(test, true, "https://media.example.test/in/a.jpg");
    cform_prefix(CFORM_CHANNEL, "as=jpeg/");
    CHECK(test, cform_sent("https://media.example.test/in/a.jpg"));
    cform_open(test, false, "https://media.example.test/in/a.webp");
    cform_prefix(CFORM_CHANNEL, "as=jpeg/");
    CHECK(test, cform_sent("https://media.example.test/in/a.webp"));
}

static void t_an_address_too_long_with_the_prefix_is_no_address(ctest_t *test) {
    char address[257] = {0};
    memset(address, 'x', 248);
    memcpy(address, "https://media.example.test/in/", 30);
    cform_open(test, true, address);
    cform_prefix(CFORM_CHANNEL, "as=jpeg/");
    CHECK(test, posting_content_lookup(&cform_state, cform_pub, &cform_view));
    CHECK_EQ_U64(test, cform_view.images[0].url_len, 256);
    address[248] = 'x';
    cform_open(test, true, address);
    CHECK(test, cform_sent(address));
    cform_prefix(CFORM_CHANNEL, "as=jpeg/");
    CHECK(test, cform_sent(NULL));
    CHECK_EQ_U64(test, cform_approval.pictures_why, 12);
}

static void t_a_prefix_does_not_change_the_approved_hash(ctest_t *test) {
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {9};
    uint8_t before[EDITORIAL_HASH_BYTES];
    uint8_t after[EDITORIAL_HASH_BYTES];
    cform_open(test, true, "https://media.example.test/in/a.webp");
    CHECK(test, posting_content_kit_hash(&cform_state, post_id, before));
    cform_prefix(CFORM_CHANNEL, "as=jpeg/");
    CHECK(test, posting_content_kit_hash(&cform_state, post_id, after));
    CHECK_EQ_MEM(test, before, 32, after, 32);
}

static void t_a_bad_prefix_is_ignored_and_counted(ctest_t *test) {
    static const char *const bad[] = {"/as/", "as", "../", "a?b/", "a#b/", "a b/", "\xD0\xB0/"};
    editorial_image_form_set form = {.prefix_bytes = 3, .channel = CFORM_CHANNEL};
    cform_open(test, true, "https://media.example.test/in/a.webp");
    cform_prefix(CFORM_CHANNEL, "as=jpeg/");
    for (size_t index = 0; index < 7; index++) cform_prefix(CFORM_CHANNEL, bad[index]);
    CHECK_EQ_U64(test, cform_unapplied(), 7);
    cform_prefix(0, "a/");
    cform_prefix(17, "a/");
    cform_text(EDITORIAL_IMAGE_FORM_SET, &form, (core_str_t){"a/", 2});
    form.prefix_bytes = 2;
    form.reserved[4] = 1;
    cform_text(EDITORIAL_IMAGE_FORM_SET, &form, (core_str_t){"a/", 2});
    CHECK_EQ_U64(test, cform_unapplied(), 11);
    CHECK_EQ_U64(test, posting_route_prefix_changes(&cform_state.places, CFORM_CHANNEL), 1);
    CHECK(test, cform_sent("https://media.example.test/in/as=jpeg/a.webp"));
}

static void t_a_prefix_has_at_most_160_bytes(ctest_t *test) {
    char prefix[162] = {0};
    memset(prefix, 'p', 160);
    prefix[159] = '/';
    cform_open(test, true, "https://media.example.test/in/a.webp");
    cform_prefix(CFORM_CHANNEL, prefix);
    CHECK_EQ_U64(test, posting_route_prefix_of(&cform_state.places, CFORM_CHANNEL).len, 160);
    prefix[159] = 'p';
    prefix[160] = '/';
    cform_prefix(CFORM_CHANNEL, prefix);
    CHECK_EQ_U64(test, posting_route_prefix_of(&cform_state.places, CFORM_CHANNEL).len, 160);
    CHECK_EQ_U64(test, cform_unapplied(), 1);
}

static editorial_route_form_set cform_form(uint16_t route_id) {
    return (editorial_route_form_set){.route_id = route_id, .channel = CFORM_CHANNEL, .parts = 3, .date_style = 1, .image_max = 1,
                                      .variant_count = 1, .enabled = 1, .lang_two = {'b', 'g'}, .text_max_chars = 1024,
                                      .variants = "square"};
}

static void t_a_post_reads_the_form_of_its_route(ctest_t *test) {
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {9};
    static const uint8_t other_id[EDITORIAL_ID_BYTES] = {8};
    editorial_route_set route = {.route_id = 7, .channel = CFORM_CHANNEL, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}};
    editorial_route_form_set form = cform_form(7);
    editorial_route_form_set removed = {.route_id = 7, .channel = CFORM_CHANNEL};
    cform_open(test, true, "https://media.example.test/in/a.webp");
    cform_fold(EDITORIAL_ROUTE_FORM_SET, &form, sizeof form);
    CHECK(test, !posting_content_post_form_of(&cform_state, post_id, &cform_found));
    cform_fold(EDITORIAL_ROUTE_SET, &route, sizeof route);
    CHECK(test, posting_content_post_form_of(&cform_state, post_id, &cform_found));
    CHECK_EQ_MEM(test, &cform_found, sizeof cform_found, &form, 140);
    CHECK(test, posting_route_form_of(&cform_state.places, 7, CFORM_CHANNEL, &cform_found));
    CHECK(test, !posting_content_post_form_of(&cform_state, other_id, &cform_found));
    cform_fold(EDITORIAL_ROUTE_FORM_SET, &removed, sizeof removed);
    CHECK(test, !posting_content_post_form_of(&cform_state, post_id, &cform_found));
    cform_fold(EDITORIAL_ROUTE_FORM_SET, &removed, sizeof removed);
    CHECK_EQ_U64(test, cform_unapplied(), 0);
}

static void t_an_invalid_form_leaves_the_last_valid_one(ctest_t *test) {
    static editorial_route_form_set forms[6];
    cform_open(test, true, "https://media.example.test/in/a.webp");
    for (size_t index = 0; index < 6; index++) forms[index] = cform_form(1);
    cform_fold(EDITORIAL_ROUTE_FORM_SET, &forms[0], sizeof forms[0]);
    forms[0].route_id = 65;
    forms[1].channel = 17;
    forms[2].parts = 128;
    forms[3].enabled = 2;
    forms[4].enabled = 0;
    forms[5].text_max_chars = 8193;
    for (size_t index = 0; index < 6; index++) cform_fold(EDITORIAL_ROUTE_FORM_SET, &forms[index], sizeof forms[index]);
    CHECK_EQ_U64(test, cform_unapplied(), 6);
    CHECK(test, posting_route_form_of(&cform_state.places, 1, CFORM_CHANNEL, &cform_found));
    CHECK_EQ_U64(test, cform_found.text_max_chars, 1024);
}

CTEST_SUITE("posting_content_form",
            {"the_prefix_of_the_channel_is_in_the_address", t_the_prefix_of_the_channel_is_in_the_address},
            {"a_star_and_an_older_star_are_both_folded", t_a_star_and_an_older_star_are_both_folded},
            {"finished_files_stay_as_stored", t_finished_files_stay_as_stored},
            {"an_address_too_long_with_the_prefix_is_no_address", t_an_address_too_long_with_the_prefix_is_no_address},
            {"a_prefix_does_not_change_the_approved_hash", t_a_prefix_does_not_change_the_approved_hash},
            {"a_bad_prefix_is_ignored_and_counted", t_a_bad_prefix_is_ignored_and_counted},
            {"a_prefix_has_at_most_160_bytes", t_a_prefix_has_at_most_160_bytes},
            {"a_post_reads_the_form_of_its_route", t_a_post_reads_the_form_of_its_route},
            {"an_invalid_form_leaves_the_last_valid_one", t_an_invalid_form_leaves_the_last_valid_one})
