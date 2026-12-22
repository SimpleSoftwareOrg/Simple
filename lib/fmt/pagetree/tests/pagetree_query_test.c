#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pagetree/pagetree.h"

static pagetree_reader pagetree_query_reader;
static pagetree_doc pagetree_query_doc;
static char pagetree_query_buf[2048];

static core_str_t pagetree_query_str(const char *text) {
    return core_str_from_cstr(text);
}

static pagetree_code pagetree_query_load(const char *text) {
    return pagetree_parse(&pagetree_query_reader, &pagetree_query_doc, pagetree_query_str(text));
}

static void pagetree_test_limits_and_codes_pinned(ctest_t *test) {
    CHECK_EQ_I64(test, PAGETREE_FORMAT_VERSION, 2);
    CHECK_EQ_I64(test, PAGETREE_LINE_MAX, 65536);
    CHECK_EQ_I64(test, PAGETREE_TOTAL_MAX, 1048576);
    CHECK_EQ_I64(test, PAGETREE_ITEMS_MAX, 2000);
    CHECK_EQ_I64(test, PAGETREE_NAME_MAX, 256);
    CHECK_EQ_I64(test, PAGETREE_TEXT_MAX, 262144);
    CHECK_EQ_I64(test, PAGETREE_SCREEN_WIDTH, 1280);
    CHECK_EQ_I64(test, PAGETREE_SCREEN_HEIGHT, 800);
    CHECK_EQ_I64(test, PAGETREE_ROLE_COUNT, 15);
    CHECK_EQ_I64(test, PAGETREE_FIND_UNUSABLE, 4);
    CHECK_EQ_I64(test, PAGETREE_FIND_DISABLED, 5);
    CHECK_EQ_I64(test, PAGETREE_FIND_PARTLY_VISIBLE, 6);
    CHECK_EQ_I64(test, PAGETREE_FIND_COVERED, 7);
    CHECK_EQ_I64(test, PAGETREE_BLOCKER_FRAME_UNREAD, 3);
    CHECK_EQ_I64(test, PAGETREE_BLOCKER_UNUSABLE, 4);
    CHECK_EQ_I64(test, PAGETREE_BLOCK_DIALOG, 5);
    CHECK_EQ_I64(test, PAGETREE_HOST_MAX, 253);
    CHECK_EQ_I64(test, PAGETREE_FRAME_HOSTS_MAX, 8);
    CHECK_EQ_I64(test, PAGETREE_TEXT_UNUSABLE, 3);
    CHECK_EQ_I64(test, PAGETREE_E_CUT, 28);
    CHECK_EQ_U64(test, sizeof(pagetree_find_result), 20u);
    CHECK_EQ_U64(test, sizeof(pagetree_blocker_result), 8u);
    CHECK_EQ_U64(test, sizeof(pagetree_text_result), 16u);
}

static void pagetree_test_find_trim_and_center(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_query_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2}\n"
        "{\"role\":\"button\",\"name\":\"  Publish  \",\"box\":[100,200,80,40],\"enabled\":true}\n"
        "{\"role\":\"button\",\"name\":\"Clipped\",\"box\":[-10,790,30,40],\"enabled\":true}\n"
        "{\"end\":2}\n"), 0);
    pagetree_find_result found = pagetree_find(&pagetree_query_doc, PAGETREE_ROLE_BUTTON, pagetree_query_str(" Publish "));
    CHECK_EQ_I64(test, found.status, 1);
    CHECK_EQ_U64(test, found.item, 0u);
    CHECK_EQ_U64(test, found.center_x, 140u);
    CHECK_EQ_U64(test, found.center_y, 220u);
    CHECK_EQ_I64(test, found.outside, 0);
    pagetree_find_result clip = pagetree_find(&pagetree_query_doc, PAGETREE_ROLE_BUTTON, pagetree_query_str("Clipped"));
    CHECK_EQ_I64(test, clip.status, 6);
    CHECK_EQ_U64(test, clip.item, 1u);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_query_doc, PAGETREE_ROLE_BUTTON, pagetree_query_str("Missing")).status, 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_query_doc, PAGETREE_ROLE_BUTTON, pagetree_query_str("   ")).status, 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_query_doc, PAGETREE_ROLE_LINK, pagetree_query_str("Publish")).status, 0);
}

static void pagetree_test_find_outside_above_below_side(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_query_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":4}\n"
        "{\"role\":\"button\",\"name\":\"Above\",\"box\":[10,-50,80,50],\"enabled\":true}\n"
        "{\"role\":\"button\",\"name\":\"Below\",\"box\":[10,800,80,30],\"enabled\":true}\n"
        "{\"role\":\"button\",\"name\":\"Right\",\"box\":[1280,100,80,30],\"enabled\":true}\n"
        "{\"role\":\"button\",\"name\":\"Left\",\"box\":[-80,100,80,30],\"enabled\":true}\n"
        "{\"end\":4}\n"), 0);
    pagetree_find_result above = pagetree_find(&pagetree_query_doc, PAGETREE_ROLE_BUTTON, pagetree_query_str("Above"));
    CHECK_EQ_I64(test, above.status, 3);
    CHECK_EQ_I64(test, above.outside, 1);
    pagetree_find_result below = pagetree_find(&pagetree_query_doc, PAGETREE_ROLE_BUTTON, pagetree_query_str("Below"));
    CHECK_EQ_I64(test, below.status, 3);
    CHECK_EQ_I64(test, below.outside, 2);
    pagetree_find_result right = pagetree_find(&pagetree_query_doc, PAGETREE_ROLE_BUTTON, pagetree_query_str("Right"));
    CHECK_EQ_I64(test, right.status, 3);
    CHECK_EQ_I64(test, right.outside, 3);
    pagetree_find_result left = pagetree_find(&pagetree_query_doc, PAGETREE_ROLE_BUTTON, pagetree_query_str("Left"));
    CHECK_EQ_I64(test, left.status, 3);
    CHECK_EQ_I64(test, left.outside, 3);
}

static void pagetree_test_two_equal_buttons_one_outside(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_query_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2}\n"
        "{\"role\":\"button\",\"name\":\"Publish\",\"box\":[100,200,80,30]}\n"
        "{\"role\":\"button\",\"name\":\"Publish\",\"box\":[100,900,80,30]}\n"
        "{\"end\":2}\n"), 0);
    pagetree_find_result res = pagetree_find(&pagetree_query_doc, PAGETREE_ROLE_BUTTON, pagetree_query_str("Publish"));
    CHECK_EQ_I64(test, res.status, 2);
}

static void pagetree_test_spoofed_names_marked_and_unequal(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_query_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":4}\n"
        "{\"role\":\"button\",\"name\":\"Pub\\u200blish\",\"box\":[10,10,80,30]}\n"
        "{\"role\":\"button\",\"name\":\"\\u202ePublish\",\"box\":[10,50,80,30]}\n"
        "{\"role\":\"button\",\"name\":\"\\u0420ublish\",\"box\":[10,90,80,30]}\n"
        "{\"role\":\"text\",\"name\":\"Publish\",\"box\":[10,130,80,30]}\n"
        "{\"end\":4}\n"), 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_query_doc, PAGETREE_ROLE_BUTTON, pagetree_query_str("Publish")).status, 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_query_doc, PAGETREE_ROLE_BUTTON, pagetree_query_str("Pub\xE2\x80\x8Blish")).status, 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_query_doc, PAGETREE_ROLE_BUTTON, pagetree_query_str("\xD0\xA0ublish")).status, 0);
    pagetree_item_info info;
    CHECK(test, pagetree_item_info_get(&pagetree_query_doc, 0u, &info));
    CHECK_EQ_U64(test, info.name_flags, 6u);
    CHECK(test, pagetree_item_info_get(&pagetree_query_doc, 1u, &info));
    CHECK_EQ_U64(test, info.name_flags, 6u);
    CHECK(test, pagetree_item_info_get(&pagetree_query_doc, 2u, &info));
    CHECK_EQ_U64(test, info.name_flags, 12u);
}

static void pagetree_test_blocker_signin_inside_page(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_query_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":3}\n"
        "{\"role\":\"frame\",\"name\":\"Embed\",\"box\":[0,0,500,400]}\n"
        "{\"role\":\"heading\",\"name\":\"Welcome\",\"box\":[10,10,200,30]}\n"
        "{\"role\":\"password\",\"name\":\"Pass\",\"box\":[10,900,200,30]}\n"
        "{\"end\":3}\n"), 0);
    pagetree_blocker_result blocker = pagetree_blocker(&pagetree_query_doc, NULL, NULL);
    CHECK_EQ_I64(test, blocker.status, 1);
    CHECK_EQ_U64(test, blocker.item, 2u);
}

static void pagetree_test_blocker_all_phrases_and_roles(ctest_t *test) {
    const char *lines[5] = {
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"alert\",\"name\":\"Solve CaPtChA now\",\"box\":[0,0,10,10]}\n{\"end\":1}\n",
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"heading\",\"name\":\"Please Verify You Are Human\",\"box\":[0,0,10,10]}\n{\"end\":1}\n",
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"text\",\"name\":\"ARE YOU A ROBOT?\",\"box\":[0,0,10,10]}\n{\"end\":1}\n",
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"frame\",\"name\":\"Security Challenge\",\"box\":[0,0,10,10]}\n{\"end\":1}\n",
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"text\",\"name\":\"unusual activity detected\",\"box\":[0,0,10,10]}\n{\"end\":1}\n"
    };
    for (size_t index = 0u; index < 5u; index++) {
        CHECK_EQ_I64(test, pagetree_query_load(lines[index]), 0);
        pagetree_blocker_result blocker = pagetree_blocker(&pagetree_query_doc, NULL, NULL);
        CHECK_EQ_I64(test, blocker.status, 2);
        CHECK_EQ_U64(test, blocker.item, 0u);
    }
}

static void pagetree_test_blocker_obfuscated_phrases(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_query_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"text\",\"name\":\"c\\u200baptcha\",\"box\":[0,0,10,10]}\n"
        "{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_query_doc, NULL, NULL).status, 2);
    CHECK_EQ_I64(test, pagetree_query_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"text\",\"name\":\"c\\u0000aptcha\",\"box\":[0,0,10,10]}\n"
        "{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_query_doc, NULL, NULL).status, 2);
    CHECK_EQ_I64(test, pagetree_query_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"text\",\"name\":\"verify\\u00a0you\\u00a0are\\u00a0human\",\"box\":[0,0,10,10]}\n"
        "{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_query_doc, NULL, NULL).status, 2);
}

static void pagetree_test_blocker_frame_unread_and_overlong_phrase(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_query_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"frame\",\"name\":\"Outer\",\"box\":[0,0,100,100]}\n"
        "{\"end\":1}\n"), 0);
    pagetree_blocker_result blocker = pagetree_blocker(&pagetree_query_doc, NULL, NULL);
    CHECK_EQ_I64(test, blocker.status, 3);
    CHECK_EQ_U64(test, blocker.item, 0u);
    const char *hdr = "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n{\"role\":\"text\",\"name\":\"";
    const char *tail = "captcha\",\"box\":[0,0,10,10]}\n{\"end\":1}\n";
    size_t hdr_len = strlen(hdr);
    size_t tail_len = strlen(tail);
    memcpy(pagetree_query_buf, hdr, hdr_len);
    memset(pagetree_query_buf + hdr_len, 'z', 270u);
    memcpy(pagetree_query_buf + hdr_len + 270u, tail, tail_len);
    size_t total = hdr_len + 270u + tail_len;
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_query_reader, &pagetree_query_doc, (core_str_t){pagetree_query_buf, total}), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_query_doc, NULL, NULL).status, 2);
    CHECK_EQ_I64(test, pagetree_query_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"Publish\",\"box\":[0,0,10,10]}\n"
        "{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_query_doc, NULL, NULL).status, 0);
}

static void pagetree_test_text_equal_allowances_and_diff(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_query_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":3}\n"
        "{\"role\":\"entry\",\"name\":\"A\",\"box\":[0,0,10,10],\"text\":\"hi\\r\\nthere\\u00a0pal\\r\\n\"}\n"
        "{\"role\":\"entry\",\"name\":\"B\",\"box\":[0,0,10,10],\"text\":\"ab\\n\\n\"}\n"
        "{\"role\":\"button\",\"name\":\"C\",\"box\":[0,0,10,10]}\n"
        "{\"end\":3}\n"), 0);
    pagetree_text_result eq_res = pagetree_text_equal(&pagetree_query_doc, 0u, pagetree_query_str("hi\nthere pal"));
    CHECK_EQ_I64(test, eq_res.status, 0);
    CHECK_EQ_U64(test, eq_res.first_diff, 0u);
    pagetree_text_result eq_lf = pagetree_text_equal(&pagetree_query_doc, 0u, pagetree_query_str("hi\nthere pal\n"));
    CHECK_EQ_I64(test, eq_lf.status, 0);
    pagetree_text_result diff_pos = pagetree_text_equal(&pagetree_query_doc, 0u, pagetree_query_str("hi\nthere xal"));
    CHECK_EQ_I64(test, diff_pos.status, 1);
    CHECK_EQ_U64(test, diff_pos.first_diff, 9u);
    pagetree_text_result two_lf = pagetree_text_equal(&pagetree_query_doc, 1u, pagetree_query_str("ab"));
    CHECK_EQ_I64(test, two_lf.status, 1);
    CHECK_EQ_U64(test, two_lf.first_diff, 2u);
    pagetree_text_result lone_cr = pagetree_text_equal(&pagetree_query_doc, 1u, pagetree_query_str("ab\r"));
    CHECK_EQ_I64(test, lone_cr.status, 1);
    CHECK_EQ_U64(test, lone_cr.first_diff, 2u);
    CHECK_EQ_I64(test, pagetree_text_equal(&pagetree_query_doc, 2u, pagetree_query_str("")).status, 2);
    CHECK_EQ_I64(test, pagetree_text_equal(&pagetree_query_doc, 3u, pagetree_query_str("")).status, 3);
}

static void pagetree_test_text_equal_edges(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_query_load(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2}\n"
        "{\"role\":\"entry\",\"name\":\"E\",\"box\":[0,0,10,10],\"text\":\"\"}\n"
        "{\"role\":\"entry\",\"name\":\"N\",\"box\":[0,0,10,10],\"text\":\"a b\"}\n"
        "{\"end\":2}\n"), 0);
    CHECK_EQ_I64(test, pagetree_text_equal(&pagetree_query_doc, 0u, pagetree_query_str("\n")).status, 0);
    CHECK_EQ_I64(test, pagetree_text_equal(&pagetree_query_doc, 0u, pagetree_query_str("\r\n")).status, 0);
    CHECK_EQ_I64(test, pagetree_text_equal(&pagetree_query_doc, 0u, pagetree_query_str("\n\n")).status, 1);
    CHECK_EQ_U64(test, pagetree_text_equal(&pagetree_query_doc, 0u, pagetree_query_str("\n\n")).first_diff, 0u);
    CHECK_EQ_I64(test, pagetree_text_equal(&pagetree_query_doc, 1u, pagetree_query_str("a\xC2\xA0" "b")).status, 0);
    CHECK_EQ_I64(test, pagetree_text_equal(&pagetree_query_doc, 1u, pagetree_query_str("a\xE2\x80\x8B" "b")).status, 1);
    CHECK_EQ_U64(test, pagetree_text_equal(&pagetree_query_doc, 1u, pagetree_query_str("a\xE2\x80\x8B" "b")).first_diff, 1u);
}

CTEST_SUITE("pagetree_query",
    {"limits_and_codes_pinned", pagetree_test_limits_and_codes_pinned},
    {"find_trim_and_center", pagetree_test_find_trim_and_center},
    {"find_outside_above_below_side", pagetree_test_find_outside_above_below_side},
    {"two_equal_buttons_one_outside", pagetree_test_two_equal_buttons_one_outside},
    {"spoofed_names_marked_and_unequal", pagetree_test_spoofed_names_marked_and_unequal},
    {"blocker_signin_inside_page", pagetree_test_blocker_signin_inside_page},
    {"blocker_all_phrases_and_roles", pagetree_test_blocker_all_phrases_and_roles},
    {"blocker_obfuscated_phrases", pagetree_test_blocker_obfuscated_phrases},
    {"blocker_frame_unread_and_overlong_phrase", pagetree_test_blocker_frame_unread_and_overlong_phrase},
    {"text_equal_allowances_and_diff", pagetree_test_text_equal_allowances_and_diff},
    {"text_equal_edges", pagetree_test_text_equal_edges})
