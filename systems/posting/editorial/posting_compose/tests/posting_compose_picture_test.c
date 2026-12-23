#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_compose/tests/posting_compose_bench.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static const char PICTURE_FOLDER[] = "https://media.example.test/poster";
static const char PICTURE_GOOD[] = "https://media.example.test/poster/week.jpg";
static const char PICTURE_OTHER[] = "https://media.example.test/poster/week-2.jpg";

static char picture_args[4096];
static char picture_text[2048];
static char picture_reply[POSTING_COMPOSE_BENCH_REPLY_BYTES];
static char picture_address[512];
static uint8_t picture_post[EDITORIAL_ID_BYTES];

static void compose_picture_open(ctest_t *test) {
    CHECK(test, posting_compose_bench_open());
    posting_compose_bench_base(PICTURE_FOLDER);
}

static void compose_picture_send(ctest_t *test, const char *text, const char *address) {
    int length = snprintf(picture_args, sizeof picture_args,
                          "{\"key\":\"week-40\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":1800000000,"
                          "\"text\":\"%s\",\"image_url\":\"%s\"}", text, address);
    CHECK(test, length > 0);
    CHECK_EQ_I64(test, posting_compose_bench_ask(picture_args), EVTEST_OK);
}

static uint8_t compose_picture_read(ctest_t *test) {
    uint8_t is_error = 0;
    CHECK(test, posting_compose_bench_reply(picture_reply, &is_error));
    return is_error;
}

static void compose_picture_refused(ctest_t *test, const char *words) {
    CHECK_EQ_U64(test, compose_picture_read(test), 1);
    CHECK_EQ_STR(test, picture_reply, words);
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_POST_IMAGES_SET), 0);
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_U64(test, posting_compose_bench_total(), 2);
}

static void compose_picture_address(ctest_t *test, const char *address, const char *words) {
    compose_picture_open(test);
    compose_picture_send(test, "Come and dance", address);
    compose_picture_refused(test, words);
}

static void compose_picture_taken(ctest_t *test, const char *address) {
    compose_picture_open(test);
    compose_picture_send(test, "Come and dance", address);
    CHECK_EQ_U64(test, compose_picture_read(test), 0);
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_POST_IMAGES_SET), 1);
}

static void compose_picture_long(uint32_t length) {
    int head = snprintf(picture_address, sizeof picture_address, "%s/", PICTURE_FOLDER);
    uint32_t used = head > 0 ? (uint32_t)head : 0u;
    while (used + 4u < length) picture_address[used++] = 'a';
    (void)snprintf(picture_address + used, sizeof picture_address - used, ".jpg");
}

static void t_compose_picture_sets_one_poster_and_says_to_look(ctest_t *test) {
    static posting_compose_bench_draft draft;
    static editorial_post_images_set change;
    static posting_pictures_image row;
    compose_picture_taken(test, PICTURE_GOOD);
    CHECK(test, posting_compose_bench_picture(&change, &row));
    CHECK(test, posting_compose_bench_wanted(&draft));
    CHECK_EQ_MEM(test, change.event_id, 16, draft.wanted.event_id, 16);
    CHECK_EQ_U64(test, change.count, 1);
    CHECK_EQ_U64(test, row.order, 0);
    CHECK_EQ_U64(test, row.var_len, 6);
    CHECK_EQ_MEM(test, row.variant, 6, "poster", 6);
    CHECK_EQ_U64(test, draft.wanted.image_count, 1);
    CHECK_EQ_MEM(test, draft.wanted.images, 6, "poster", 6);
    CHECK(test, strstr(picture_reply, "revision: 1\npicture: https://media.example.test/poster/week.jpg\n"
                                      "next: open this address once and look at the picture before you approve; "
                                      "then show the post and approve it with the content hash shown\n") != NULL);
}

static void t_compose_picture_needs_a_folder(ctest_t *test) {
    CHECK(test, posting_compose_bench_open());
    compose_picture_send(test, "Come and dance", PICTURE_GOOD);
    compose_picture_refused(test,
                            "Refused: no picture folder is set; ask the owner to set image_base with posting_setup, then try again.\n");
}

static void t_compose_picture_stays_inside_the_folder(ctest_t *test) {
    static const char words[] =
        "Refused: this address is not inside the picture folder; put the picture there and give that address.\n";
    compose_picture_address(test, "https://media.example.test/posters/week.jpg", words);
    compose_picture_address(test, "https://media.example.test.other.invalid/poster/week.jpg", words);
}

static void t_compose_picture_address_of_256_and_257_bytes(ctest_t *test) {
    compose_picture_long(256);
    CHECK_EQ_U64(test, strlen(picture_address), 256);
    compose_picture_taken(test, picture_address);
    compose_picture_long(257);
    CHECK_EQ_U64(test, strlen(picture_address), 257);
    compose_picture_address(test, picture_address,
                            "Refused: image_url must start with https://, have at most 256 characters and no spaces; "
                            "give the picture's public address.\n");
}

static void t_compose_picture_refuses_other_shapes(ctest_t *test) {
    static const char words[] = "Refused: image_url must start with https://, have at most 256 characters and no spaces; "
                                "give the picture's public address.\n";
    compose_picture_address(test, "http://media.example.test/poster/week.jpg", words);
    compose_picture_address(test, "https://media.example.test/poster/we ek.jpg", words);
    compose_picture_address(test, "https://media.example.test/poster/w\\u0435ek.jpg", words);
    compose_picture_address(test, "", words);
}

static void t_compose_picture_refuses_tricks(ctest_t *test) {
    static const char words[] =
        "Refused: image_url must have no ?, #, %, backslash or .. part; give the plain address of the picture file.\n";
    compose_picture_address(test, "https://media.example.test/poster/../week.jpg", words);
    compose_picture_address(test, "https://media.example.test/poster/./week.jpg", words);
    compose_picture_address(test, "https://media.example.test/poster/%2e%2e/week.jpg", words);
    compose_picture_address(test, "https://media.example.test/poster/week.gif?name=.jpg", words);
    compose_picture_address(test, "https://media.example.test/poster/week.gif#.jpg", words);
    compose_picture_address(test, "https://media.example.test/poster/a\\\\week.jpg", words);
}

static void t_compose_picture_ending_is_jpg_or_png(ctest_t *test) {
    static const char words[] =
        "Refused: image_url must end in .jpg, .jpeg or .png; give the address of the finished picture file.\n";
    compose_picture_address(test, "https://media.example.test/poster/week.gif", words);
    compose_picture_address(test, "https://media.example.test/poster/week", words);
    compose_picture_address(test, "https://media.example.test/poster/.jpg", words);
    compose_picture_address(test, "https://media.example.test/poster/week.jpg/", words);
    compose_picture_taken(test, "https://media.example.test/poster/week.JPG");
    compose_picture_taken(test, "https://media.example.test/poster/week.Jpeg");
    compose_picture_taken(test, "https://media.example.test/poster/week.PNG");
}

static void t_compose_picture_jpeg_only_channel(ctest_t *test) {
    compose_picture_open(test);
    posting_compose_bench_content()->channels[0].desc.media_formats = EDITORIAL_MEDIA_JPEG;
    compose_picture_send(test, "Come and dance", "https://media.example.test/poster/week.png");
    compose_picture_refused(
        test, "Refused: this channel takes only .jpg or .jpeg pictures; save the picture as JPEG and give that address.\n");
}

static void t_compose_picture_is_one_text_address(ctest_t *test) {
    compose_picture_open(test);
    CHECK_EQ_I64(test, posting_compose_bench_ask(
                           "{\"key\":\"week-40\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,"
                           "\"text\":\"x\",\"image_url\":[\"a\",\"b\",\"c\",\"d\",\"e\"]}"), EVTEST_OK);
    compose_picture_refused(test, "Refused: image_url must be one address as text; a post takes one picture here.\n");
}

static void compose_picture_limits(ctest_t *test, uint32_t length, uint16_t bare) {
    posting_content_channel *slot;
    compose_picture_open(test);
    slot = &posting_compose_bench_content()->channels[0];
    slot->desc.caption_max_chars = 1024u;
    slot->desc.text_max_chars = bare;
    memset(picture_text, 'a', length);
    picture_text[length] = '\0';
    compose_picture_send(test, picture_text, PICTURE_GOOD);
}

static void t_compose_picture_caption_of_1024_and_1025(ctest_t *test) {
    compose_picture_limits(test, 1024, 4096);
    CHECK_EQ_U64(test, compose_picture_read(test), 0);
    compose_picture_limits(test, 1025, 4096);
    compose_picture_refused(test, "Refused: the text has 1025 characters, 1 over the 1024 this channel allows with a "
                                  "picture (4096 without), so shorten the text or leave out the picture.\n");
    compose_picture_limits(test, 1025, 0);
    compose_picture_refused(test, "Refused: the text has 1025 characters, 1 over the 1024 this channel allows with a "
                                  "picture (no limit without), so shorten the text or leave out the picture.\n");
}

static void t_compose_picture_channel_may_need_one(ctest_t *test) {
    compose_picture_open(test);
    posting_compose_bench_content()->channels[0].desc.image_min = 1u;
    CHECK_EQ_I64(test, posting_compose_bench_ask(
                           "{\"key\":\"week-40\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"x\"}"),
                 EVTEST_OK);
    compose_picture_refused(test, "Refused: this channel needs a picture; add image_url, the address of the finished picture.\n");
}

static void t_compose_picture_refused_draft_sets_nothing(ctest_t *test) {
    compose_picture_open(test);
    posting_compose_bench_channel(1u, 0u, 0u);
    compose_picture_send(test, "Come and dance", PICTURE_GOOD);
    compose_picture_refused(test, "Refused: the channel is not set up or is disabled.\n");
}

static void compose_picture_fill_book(void) {
    posting_content_state *content = posting_compose_bench_content();
    for (uint32_t slot = 0; slot < POSTING_PICTURES_ROWS; slot++) {
        uint8_t event_id[EDITORIAL_ID_BYTES] = {0};
        posting_approval_mark_no_event(event_id);
        memcpy(event_id + 8, &slot, sizeof slot);
        content->posts[slot].used = 1u;
        content->posts[slot].state = EDITORIAL_POST_DRAFT;
        memcpy(content->posts[slot].event_id, event_id, sizeof event_id);
        content->pictures.rows[slot].used = 1u;
        memcpy(content->pictures.rows[slot].event_id, event_id, sizeof event_id);
    }
}

static void t_compose_picture_full_book_refuses(ctest_t *test) {
    compose_picture_open(test);
    compose_picture_fill_book();
    compose_picture_send(test, "Come and dance", PICTURE_GOOD);
    compose_picture_refused(test,
                            "Refused: too many written posts with pictures are waiting; withdraw or reject one, then try again.\n");
}

static posts_entry *compose_picture_made(ctest_t *test) {
    posting_compose_bench_draft draft;
    posts_state *posts;
    compose_picture_taken(test, PICTURE_GOOD);
    CHECK(test, posting_compose_bench_wanted(&draft));
    memcpy(picture_post, draft.wanted.post_id, sizeof picture_post);
    CHECK(test, posting_compose_bench_keep());
    posts = posting_compose_bench_posts();
    CHECK_EQ_U64(test, posts->count, 1);
    return &posts->entries[0];
}

static void compose_picture_replace(ctest_t *test, const char *address) {
    char shown[2u * EDITORIAL_ID_BYTES + 1u];
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(shown + 2u * index, 3u, "%02x", picture_post[index]);
    (void)snprintf(picture_args, sizeof picture_args, "{\"post_id\":\"%s\",\"image_url\":\"%s\"}", shown, address);
    CHECK_EQ_I64(test, posting_compose_bench_ask(picture_args), EVTEST_OK);
}

static void compose_picture_told(ctest_t *test, uint8_t state, const char *words) {
    posts_entry *entry = compose_picture_made(test);
    entry->state = state;
    compose_picture_replace(test, PICTURE_OTHER);
    CHECK_EQ_U64(test, compose_picture_read(test), 0);
    CHECK(test, strstr(picture_reply, words) != NULL);
    CHECK(test, strstr(picture_reply, "picture: https://media.example.test/poster/week-2.jpg\n") != NULL);
    CHECK(test, strstr(picture_reply, "next: open this address once and look at the picture") != NULL);
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_POST_IMAGES_SET), 1);
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_U64(test, posting_compose_bench_total(), 3);
}

static void t_compose_picture_replace_says_what_the_state_means(ctest_t *test) {
    static const char approved[] = "The picture is replaced and the old approval no longer holds, so nothing will be sent.\n";
    compose_picture_told(test, EDITORIAL_POST_DRAFT, "The picture is replaced; the post is still a draft.\n");
    compose_picture_told(test, EDITORIAL_POST_STALE_STATE,
                         "The picture is replaced; the post is stale, so nothing will be sent.\n");
    compose_picture_told(test, EDITORIAL_POST_APPROVED_STATE, approved);
    compose_picture_told(test, EDITORIAL_POST_SCHEDULED_STATE, approved);
}

static void compose_picture_unchanged(ctest_t *test, const char *words) {
    CHECK_EQ_U64(test, compose_picture_read(test), 1);
    CHECK(test, strstr(picture_reply, words) != NULL);
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_POST_IMAGES_SET), 0);
    CHECK_EQ_U64(test, posting_compose_bench_total(), 2);
}

static void compose_picture_published(ctest_t *test, uint8_t state, const char *words) {
    publications_book *book;
    (void)compose_picture_made(test);
    book = posting_compose_bench_publications();
    memcpy(book->records[0].post_id, picture_post, sizeof picture_post);
    book->records[0].state = state;
    book->count = 1u;
    compose_picture_replace(test, PICTURE_OTHER);
    compose_picture_unchanged(test, words);
}

static void t_compose_picture_leaves_what_may_be_out(ctest_t *test) {
    static const char busy[] = "Nothing was changed: this post is being sent or may already be out; "
                               "look at show and at the channel first.\n";
    static const char live[] = "Nothing was changed: this post is already live, and a new picture does not reach it.\n";
    posts_entry *entry;
    compose_picture_published(test, EDITORIAL_PUB_IN_FLIGHT_STATE, busy);
    compose_picture_published(test, EDITORIAL_PUB_UNKNOWN_STATE, busy);
    compose_picture_published(test, EDITORIAL_PUB_WAITS_PERSON_STATE, busy);
    compose_picture_published(test, EDITORIAL_PUB_LIVE_STATE, live);
    entry = compose_picture_made(test);
    entry->is_live = 1u;
    compose_picture_replace(test, PICTURE_OTHER);
    compose_picture_unchanged(test, live);
}

static void compose_picture_closed(ctest_t *test, uint8_t state) {
    posts_entry *entry = compose_picture_made(test);
    entry->state = state;
    compose_picture_replace(test, PICTURE_OTHER);
    compose_picture_unchanged(test, "Nothing was changed: this post is rejected or withdrawn; use edit to make it a draft "
                                    "again, then replace the picture.\n");
}

static void t_compose_picture_leaves_closed_posts(ctest_t *test) {
    compose_picture_closed(test, EDITORIAL_POST_REJECTED_STATE);
    compose_picture_closed(test, EDITORIAL_POST_WITHDRAWN_STATE);
}

static void t_compose_picture_same_address_changes_nothing(ctest_t *test) {
    (void)compose_picture_made(test);
    compose_picture_replace(test, PICTURE_GOOD);
    compose_picture_unchanged(test, "Nothing was changed: the post already has this picture address.\n");
}

static void t_compose_picture_replace_checks_the_address(ctest_t *test) {
    (void)compose_picture_made(test);
    compose_picture_replace(test, "https://media.example.test/other/week.jpg");
    compose_picture_unchanged(test, "Refused: this address is not inside the picture folder;");
}

static void t_compose_picture_replace_needs_a_written_post_with_a_poster(ctest_t *test) {
    static const char unnamed[] = "Refused: this post has no single picture to replace; "
                                  "withdraw it and compose it again with image_url under a new key.\n";
    posts_entry *entry = compose_picture_made(test);
    entry->image_count = 0u;
    compose_picture_replace(test, PICTURE_OTHER);
    compose_picture_unchanged(test, unnamed);
    entry = compose_picture_made(test);
    entry->images[0] = 'w';
    compose_picture_replace(test, PICTURE_OTHER);
    compose_picture_unchanged(test, unnamed);
    entry = compose_picture_made(test);
    entry->event_id[0] ^= 1u;
    compose_picture_replace(test, PICTURE_OTHER);
    compose_picture_unchanged(test, "Refused: this post belongs to a calendar event; change the picture on the event, not here.\n");
}

static void compose_picture_words(ctest_t *test, const char *args, const char *words) {
    compose_picture_open(test);
    CHECK_EQ_I64(test, posting_compose_bench_ask(args), EVTEST_OK);
    compose_picture_refused(test, words);
}

static void t_compose_picture_replace_arguments(ctest_t *test) {
    compose_picture_words(test, "{\"post_id\":\"00112233445566778899aabbccddeeff\",\"text\":\"x\",\"image_url\":\"a\"}",
                          "Refused: to replace a picture give only post_id and image_url.\n");
    compose_picture_words(test, "{\"post_id\":\"00112233445566778899aabbccddeeff\"}",
                          "Refused: give image_url, the new picture's public address, together with post_id.\n");
    compose_picture_words(test, "{\"post_id\":\"0011\",\"image_url\":\"a\"}",
                          "Refused: post_id must be the 32 hex digits of a post; use waiting to find it.\n");
    compose_picture_words(test, "{\"post_id\":\"00112233445566778899aabbccddeeff\",\"image_url\":\"a\"}",
                          "Refused: there is no such post; use waiting to find its post_id.\n");
}

static void t_compose_picture_replace_needs_an_editor(ctest_t *test) {
    posting_compose_bench_call call = {.person = POSTING_COMPOSE_BENCH_READER, .tool = 22u, .caller = 1u};
    compose_picture_open(test);
    call.args = core_str_from_cstr("{\"post_id\":\"00112233445566778899aabbccddeeff\",\"image_url\":\"a\"}");
    CHECK_EQ_I64(test, posting_compose_bench_submit(&call), EVTEST_OK);
    compose_picture_refused(test, "Refused: you do not have permission for this posting action.\n");
}

static posts_entry *compose_picture_second(ctest_t *test) {
    posts_entry *first = compose_picture_made(test);
    posts_state *posts = posting_compose_bench_posts();
    posts->entries[1] = *first;
    posts->entries[1].post_id[0] ^= 1u;
    posts->entries[1].channel = 2u;
    return &posts->entries[1];
}

static void compose_picture_held(ctest_t *test, const char *words) {
    char shown[2u * EDITORIAL_ID_BYTES + 1u];
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        uint8_t byte = posting_compose_bench_posts()->entries[1].post_id[index];
        (void)snprintf(shown + 2u * index, 3u, "%02x", byte);
    }
    compose_picture_replace(test, PICTURE_OTHER);
    compose_picture_unchanged(test, words);
    CHECK(test, strstr(picture_reply, shown) != NULL);
}

static void t_compose_picture_a_live_sharer_blocks_the_new_picture(ctest_t *test) {
    posts_entry *second = compose_picture_second(test);
    second->is_live = 1u;
    compose_picture_held(test, "shares this picture and is live or may be going out;");
}

static void t_compose_picture_a_sharer_with_other_pictures_blocks(ctest_t *test) {
    posts_entry *second = compose_picture_second(test);
    second->images[0] = 'w';
    compose_picture_held(test, "uses other pictures under this key;");
}

static void t_compose_picture_every_sharer_channel_must_take_the_file(ctest_t *test) {
    (void)compose_picture_second(test);
    posting_compose_bench_channel(2u, 0u, 1u);
    posting_compose_bench_content()->channels[1].desc.media_formats = EDITORIAL_MEDIA_JPEG;
    compose_picture_replace(test, "https://media.example.test/poster/week-2.png");
    compose_picture_unchanged(test, "Refused: this channel takes only .jpg or .jpeg pictures;");
}

static void t_compose_picture_a_withdrawn_sharer_is_listed(ctest_t *test) {
    posts_entry *second = compose_picture_second(test);
    second->state = EDITORIAL_POST_WITHDRAWN_STATE;
    compose_picture_replace(test, PICTURE_OTHER);
    CHECK_EQ_U64(test, compose_picture_read(test), 0);
    CHECK(test, strstr(picture_reply, " channel=2 lang=en: rejected or withdrawn, will not be sent\n") != NULL);
}

CTEST_SUITE("posting_compose_picture",
            {"sets_one_poster_and_says_to_look", t_compose_picture_sets_one_poster_and_says_to_look},
            {"needs_a_folder", t_compose_picture_needs_a_folder},
            {"stays_inside_the_folder", t_compose_picture_stays_inside_the_folder},
            {"address_of_256_and_257_bytes", t_compose_picture_address_of_256_and_257_bytes},
            {"refuses_other_shapes", t_compose_picture_refuses_other_shapes},
            {"refuses_tricks", t_compose_picture_refuses_tricks},
            {"ending_is_jpg_or_png", t_compose_picture_ending_is_jpg_or_png},
            {"jpeg_only_channel", t_compose_picture_jpeg_only_channel},
            {"is_one_text_address", t_compose_picture_is_one_text_address},
            {"caption_of_1024_and_1025", t_compose_picture_caption_of_1024_and_1025},
            {"channel_may_need_one", t_compose_picture_channel_may_need_one},
            {"refused_draft_sets_nothing", t_compose_picture_refused_draft_sets_nothing},
            {"full_book_refuses", t_compose_picture_full_book_refuses},
            {"replace_says_what_the_state_means", t_compose_picture_replace_says_what_the_state_means},
            {"leaves_what_may_be_out", t_compose_picture_leaves_what_may_be_out},
            {"leaves_closed_posts", t_compose_picture_leaves_closed_posts},
            {"same_address_changes_nothing", t_compose_picture_same_address_changes_nothing},
            {"replace_checks_the_address", t_compose_picture_replace_checks_the_address},
            {"replace_needs_a_written_post_with_a_poster", t_compose_picture_replace_needs_a_written_post_with_a_poster},
            {"replace_arguments", t_compose_picture_replace_arguments},
            {"replace_needs_an_editor", t_compose_picture_replace_needs_an_editor},
            {"a_live_sharer_blocks_the_new_picture", t_compose_picture_a_live_sharer_blocks_the_new_picture},
            {"a_sharer_with_other_pictures_blocks", t_compose_picture_a_sharer_with_other_pictures_blocks},
            {"every_sharer_channel_must_take_the_file", t_compose_picture_every_sharer_channel_must_take_the_file},
            {"a_withdrawn_sharer_is_listed", t_compose_picture_a_withdrawn_sharer_is_listed})
