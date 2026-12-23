#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_route/posting_route.h"

typedef struct picture_case {
    const char *base;
    const char *stored;
    const char *sent;
} picture_case;

static const picture_case PICTURE_CASES[] = {
    {"https://media.example.test", "https://media.example.test/a.webp", "https://media.example.test/as=jpeg/a.webp"},
    {"https://media.example.test/", "https://media.example.test/a.webp", "https://media.example.test/as=jpeg/a.webp"},
    {"https://media.example.test/in", "https://media.example.test/in/b/a.webp?v=1", "https://media.example.test/in/as=jpeg/b/a.webp?v=1"},
    {"https://media.example.test", "https://media.example.test/a.jpg", "https://media.example.test/a.jpg"},
    {"https://media.example.test", "https://media.example.test/a.jpeg", "https://media.example.test/a.jpeg"},
    {"https://media.example.test", "https://media.example.test/a.JPG", "https://media.example.test/a.JPG"},
    {"https://media.example.test", "https://media.example.test/a.Jpeg", "https://media.example.test/a.Jpeg"},
    {"https://media.example.test", "https://media.example.test/a.jpg?size=2#top", "https://media.example.test/a.jpg?size=2#top"},
    {"https://media.example.test", "https://media.example.test/a.webp?was=a.jpg", "https://media.example.test/as=jpeg/a.webp?was=a.jpg"},
    {"https://media.example.test", "https://media.example.test/a.webp#.jpg", "https://media.example.test/as=jpeg/a.webp#.jpg"},
    {"https://media.example.test", "https://media.example.test/a.jpg.webp", "https://media.example.test/as=jpeg/a.jpg.webp"},
    {"https://media.example.test", "https://media.example.test/jpg", "https://media.example.test/as=jpeg/jpg"},
    {"https://media.example.test", "https://media.example.test/a.jp\xD0\xB3", "https://media.example.test/as=jpeg/a.jp\xD0\xB3"},
    {"https://media.example.test", "https://media.example.test", NULL},
    {"https://media.example.test", "https://media.example.test/", NULL},
    {"https://media.example.test/", "https://media.example.test/", NULL},
    {"", "https://media.example.test/a.webp", NULL}
};

static posting_route_table picture_table;
static posting_route_address picture_sent;

static void picture_prefix(ctest_t *test, uint8_t channel, const char *prefix) {
    CHECK(test, posting_route_take_prefix(&picture_table, channel, core_str_from_cstr(prefix)));
}

static bool picture_goes_as(uint8_t channel, const picture_case *item) {
    posting_route_picture picture = {.base = core_str_from_cstr(item->base), .stored = core_str_from_cstr(item->stored)};
    bool goes = posting_route_outgoing(&picture_table, channel, &picture, &picture_sent);
    if (!goes) return item->sent == NULL && picture_sent.len == 0;
    return item->sent != NULL && picture_sent.len == strlen(item->sent) && memcmp(picture_sent.text, item->sent, picture_sent.len) == 0;
}

static void t_the_prefix_stands_between_base_and_path(ctest_t *test) {
    memset(&picture_table, 0, sizeof picture_table);
    picture_prefix(test, 3, "as=jpeg/");
    CHECK_EQ_U64(test, sizeof PICTURE_CASES / sizeof PICTURE_CASES[0], 17);
    for (size_t index = 0; index < sizeof PICTURE_CASES / sizeof PICTURE_CASES[0]; index++) {
        CHECK(test, picture_goes_as(3, &PICTURE_CASES[index]));
    }
}

static const picture_case PICTURE_STARS[] = {
    {"https://media.example.test", "https://media.example.test/a.webp", "https://media.example.test/jpeg/a.webp.jpeg"},
    {"https://media.example.test/in/", "https://media.example.test/in/b/c/a.webp", "https://media.example.test/in/jpeg/b/c/a.webp.jpeg"},
    {"https://media.example.test", "https://media.example.test/a.webp?v=1#top", "https://media.example.test/jpeg/a.webp.jpeg?v=1#top"},
    {"https://media.example.test", "https://media.example.test/a%20b.webp", "https://media.example.test/jpeg/a%20b.webp.jpeg"},
    {"https://media.example.test", "https://media.example.test/a*b.png", "https://media.example.test/jpeg/a*b.png.jpeg"},
    {"https://media.example.test", "https://media.example.test/a.jpg", "https://media.example.test/a.jpg"},
    {"https://media.example.test", "https://media.example.test/a.JPEG?v=1", "https://media.example.test/a.JPEG?v=1"},
    {"https://media.example.test", "https://media.example.test/", NULL}
};

static void t_a_star_is_where_the_path_stands(ctest_t *test) {
    memset(&picture_table, 0, sizeof picture_table);
    picture_prefix(test, 2, "jpeg/*.jpeg");
    for (size_t index = 0; index < sizeof PICTURE_STARS / sizeof PICTURE_STARS[0]; index++) {
        CHECK(test, picture_goes_as(2, &PICTURE_STARS[index]));
    }
}

static void t_an_older_star_before_a_slash_is_a_plain_letter(ctest_t *test) {
    picture_case item = {"https://media.example.test", "https://media.example.test/a.webp", "https://media.example.test/a*b/a.webp"};
    memset(&picture_table, 0, sizeof picture_table);
    picture_prefix(test, 2, "a*b/");
    CHECK(test, picture_goes_as(2, &item));
    picture_prefix(test, 2, "jpeg/*.jpeg/");
    item.sent = "https://media.example.test/jpeg/*.jpeg/a.webp";
    CHECK(test, picture_goes_as(2, &item));
}

static void t_without_a_prefix_every_address_goes_as_stored(ctest_t *test) {
    static const uint8_t channels[] = {0, 1, 2, 4, 16, 17, 255};
    memset(&picture_table, 0, sizeof picture_table);
    picture_prefix(test, 3, "as=jpeg/");
    for (size_t index = 0; index < sizeof channels; index++) {
        picture_case item = PICTURE_CASES[0];
        item.sent = item.stored;
        CHECK(test, picture_goes_as(channels[index], &item));
    }
}

static void picture_of_length(char stored[300], size_t len) {
    memset(stored, 0, 300);
    memset(stored, 'x', len);
    memcpy(stored, "https://media.example.test/", 27);
}

static void t_the_address_ends_at_256_bytes(ctest_t *test) {
    char stored[300];
    posting_route_picture picture = {.base = core_str_from_cstr("https://media.example.test")};
    memset(&picture_table, 0, sizeof picture_table);
    picture_prefix(test, 1, "as=jpeg/");
    picture_of_length(stored, 248);
    picture.stored = (core_str_t){stored, 248};
    CHECK(test, posting_route_outgoing(&picture_table, 1, &picture, &picture_sent));
    CHECK_EQ_U64(test, picture_sent.len, 256);
    CHECK(test, picture_sent.text[255] == 'x');
    picture_of_length(stored, 249);
    picture.stored.len = 249;
    CHECK(test, !posting_route_outgoing(&picture_table, 1, &picture, &picture_sent));
    CHECK_EQ_U64(test, picture_sent.len, 0);
    picture_of_length(stored, 257);
    picture.stored.len = 256;
    CHECK(test, posting_route_outgoing(&picture_table, 2, &picture, &picture_sent));
    picture.stored.len = 257;
    CHECK(test, !posting_route_outgoing(&picture_table, 2, &picture, &picture_sent));
}

static void t_the_address_with_a_star_ends_at_256_bytes(ctest_t *test) {
    char stored[300];
    posting_route_picture picture = {.base = core_str_from_cstr("https://media.example.test")};
    memset(&picture_table, 0, sizeof picture_table);
    picture_prefix(test, 1, "jpeg/*.jpeg");
    picture_of_length(stored, 246);
    picture.stored = (core_str_t){stored, 246};
    CHECK(test, posting_route_outgoing(&picture_table, 1, &picture, &picture_sent));
    CHECK_EQ_U64(test, picture_sent.len, 256);
    CHECK_EQ_MEM(test, picture_sent.text + 250, 6, "x.jpeg", 6);
    picture_of_length(stored, 247);
    picture.stored.len = 247;
    CHECK(test, !posting_route_outgoing(&picture_table, 1, &picture, &picture_sent));
    CHECK_EQ_U64(test, picture_sent.len, 0);
}

static void t_no_stored_address_gives_none(ctest_t *test) {
    posting_route_picture picture = {.base = core_str_from_cstr("https://media.example.test")};
    memset(&picture_table, 0, sizeof picture_table);
    CHECK(test, !posting_route_outgoing(&picture_table, 1, &picture, &picture_sent));
}

static void t_only_a_real_change_of_the_prefix_counts(ctest_t *test) {
    static const char *const steps[] = {"", "as=jpeg/", "as=jpeg/", "as=png/", "as=jpeg/", "", ""};
    static const uint32_t counts[] = {0, 1, 1, 2, 3, 4, 4};
    memset(&picture_table, 0, sizeof picture_table);
    for (size_t index = 0; index < 7; index++) {
        picture_prefix(test, 16, steps[index]);
        CHECK_EQ_U64(test, posting_route_prefix_changes(&picture_table, 16), counts[index]);
        CHECK_EQ_U64(test, posting_route_prefix_of(&picture_table, 16).len, strlen(steps[index]));
    }
    CHECK_EQ_U64(test, posting_route_prefix_changes(&picture_table, 15), 0);
    CHECK_EQ_U64(test, posting_route_prefix_changes(&picture_table, 0), 0);
    CHECK_EQ_U64(test, posting_route_prefix_changes(&picture_table, 17), 0);
}

static void t_a_prefix_has_160_bytes_and_a_channel(ctest_t *test) {
    char prefix[161];
    memset(prefix, 'p', sizeof prefix);
    memset(&picture_table, 0, sizeof picture_table);
    CHECK(test, posting_route_take_prefix(&picture_table, 1, (core_str_t){prefix, 160}));
    CHECK_EQ_U64(test, posting_route_prefix_of(&picture_table, 1).len, 160);
    CHECK(test, !posting_route_take_prefix(&picture_table, 1, (core_str_t){prefix, 161}));
    CHECK(test, !posting_route_take_prefix(&picture_table, 1, (core_str_t){NULL, 4}));
    CHECK(test, !posting_route_take_prefix(&picture_table, 0, (core_str_t){prefix, 4}));
    CHECK(test, !posting_route_take_prefix(&picture_table, 17, (core_str_t){prefix, 4}));
    CHECK_EQ_U64(test, posting_route_prefix_of(&picture_table, 1).len, 160);
    CHECK_EQ_U64(test, posting_route_prefix_changes(&picture_table, 1), 1);
    CHECK_EQ_U64(test, posting_route_prefix_of(&picture_table, 0).len, 0);
    CHECK_EQ_U64(test, posting_route_prefix_of(&picture_table, 17).len, 0);
}

CTEST_SUITE("posting_route_picture",
            {"the_prefix_stands_between_base_and_path", t_the_prefix_stands_between_base_and_path},
            {"a_star_is_where_the_path_stands", t_a_star_is_where_the_path_stands},
            {"an_older_star_before_a_slash_is_a_plain_letter", t_an_older_star_before_a_slash_is_a_plain_letter},
            {"the_address_with_a_star_ends_at_256_bytes", t_the_address_with_a_star_ends_at_256_bytes},
            {"without_a_prefix_every_address_goes_as_stored", t_without_a_prefix_every_address_goes_as_stored},
            {"the_address_ends_at_256_bytes", t_the_address_ends_at_256_bytes},
            {"no_stored_address_gives_none", t_no_stored_address_gives_none},
            {"only_a_real_change_of_the_prefix_counts", t_only_a_real_change_of_the_prefix_counts},
            {"a_prefix_has_160_bytes_and_a_channel", t_a_prefix_has_160_bytes_and_a_channel})
