#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootpages/rootpages.h"

enum { LONG_BYTES = 300, PARTS = 8 };

static const char GOOD_AUDIENCE[] = "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";
static const char OTHER_AUDIENCE[] = "ff112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";
static const char KEYS_AUDIENCE_TEXT[] = "fe112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";

static char pages_long[LONG_BYTES + 1];
static root_pages_part parts[PARTS];

static core_str_t pages_text(const char *text) {
    return text == NULL ? (core_str_t){NULL, 0} : core_str_from_cstr(text);
}

static root_pages_lines pages_good(void) {
    return (root_pages_lines){.port = pages_text("18101"), .origin = pages_text("https://club.example.org"), .audience = pages_text(GOOD_AUDIENCE)};
}

static root_pages_verdict pages_judged(const root_pages_lines *lines) {
    root_pages_around around = {.issuer = pages_text("https://issuer.example"),
                                .audiences = {pages_text(OTHER_AUDIENCE), pages_text(KEYS_AUDIENCE_TEXT)},
                                .ports = {8080, 18090, 18095, 18100}};
    around.origins[0] = pages_text("https://keys.example.org");
    around.origins[1] = pages_text("https://media.example.org");
    around.origins[ROOT_PAGES_OTHER_ORIGINS - 1] = pages_text("https://mcp.example.org");
    return root_pages_judge(lines, &around);
}

static bool pages_says(const root_pages_lines *lines, const char *sentence) {
    root_pages_verdict verdict = pages_judged(lines);
    return verdict.problem != NULL && strcmp(verdict.problem, sentence) == 0;
}

static bool port_good(const char *text) {
    root_pages_lines lines = pages_good();
    lines.port = pages_text(text);
    if (pages_judged(&lines).problem == NULL) return true;
    if (!pages_says(&lines, "PAGE_PORT is used by another part of this server or is no port")) abort();
    return false;
}

static bool origin_good(const char *text) {
    root_pages_lines lines = pages_good();
    lines.origin = pages_text(text);
    if (pages_judged(&lines).problem == NULL) return true;
    if (!pages_says(&lines, "PAGE_ORIGIN must be https and an address of its own")) abort();
    return false;
}

static bool audience_good(const char *text) {
    root_pages_lines lines = pages_good();
    lines.audience = pages_text(text);
    if (pages_judged(&lines).problem == NULL) return true;
    if (!pages_says(&lines, "PAGE_AUDIENCE must be the audience of the page's own sign-in")) abort();
    return false;
}

static bool viewer_sound(const char *text) {
    return root_pages_viewer_sound(pages_text(text), pages_text("11112222333344445555666677778888.access"),
                                   pages_text("22223333444455556666777788889999.access"),
                                   pages_text("3333444455556666777788889999aaaa.access"));
}

static void t_a_viewer_is_one_client_id_and_not_a_service(ctest_t *test) {
    static const char *const wrong[] = {"11112222333344445555666677778888.access", "22223333444455556666777788889999.access",
                                        "3333444455556666777788889999aaaa.access", "0123456789abcdef0123456789abcde.access",
                                        "0123456789abcdef0123456789abcdef0.access", "0123456789abcdef0123456789abcdeF.access",
                                        "0123456789abcdef0123456789abcdeg.access", "0123456789abcdef0123456789abcdef.acces",
                                        "0123456789abcdef0123456789abcdef.accesx", "0123456789abcdef0123456789abcdef-access", "*", "", NULL};
    CHECK(test, viewer_sound("0123456789abcdef0123456789abcdef.access"));
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK(test, !viewer_sound(wrong[index]));
}

static void t_three_good_lines_pass(ctest_t *test) {
    root_pages_lines lines = pages_good();
    CHECK(test, pages_judged(&lines).problem == NULL);
    CHECK_EQ_U64(test, pages_judged(&lines).port, 18101);
}

static void t_the_three_lines_belong_together(ctest_t *test) {
    for (uint32_t given = 0; given < 7; given++) {
        root_pages_lines lines = pages_good();
        if ((given & 1u) == 0) lines.port = pages_text(NULL);
        if ((given & 2u) == 0) lines.origin = pages_text(NULL);
        if ((given & 4u) == 0) lines.audience = pages_text(NULL);
        CHECK(test, pages_says(&lines, "PAGE_PORT, PAGE_ORIGIN and PAGE_AUDIENCE belong together"));
    }
}

static void t_the_port_is_1024_to_65535_and_free(ctest_t *test) {
    static const char *const wrong[] = {"1023", "65536", "0", "99999999999999999999999", "", "18101x", " 18101", "-18101", "018101",
                                        "8080", "18090", "18095", "18100"};
    CHECK(test, port_good("1024"));
    CHECK(test, port_good("65535"));
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK(test, !port_good(wrong[index]));
}

static void t_the_origin_is_https_and_its_own(ctest_t *test) {
    static const char *const wrong[] = {"", "https://", "http://club.example.org", "https://club.example.org/", "https://club.example.org/x",
                                        "https://club.example.org:8443", "https://club example.org", "https://keys.example.org",
                                        "https://media.example.org", "https://mcp.example.org", "https://name@club.example.org",
                                        "https://name:word@club.example.org", "https://club.example.org@other.example"};
    CHECK(test, origin_good("https://a.example"));
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK(test, !origin_good(wrong[index]));
}

static void t_an_origin_of_257_bytes_is_refused(ctest_t *test) {
    memset(pages_long, 'a', sizeof pages_long - 1u);
    memcpy(pages_long, "https://", 8);
    for (uint32_t dot = 40; dot < LONG_BYTES; dot += 40) pages_long[dot] = '.';
    pages_long[257] = '\0';
    CHECK(test, !origin_good(pages_long));
    pages_long[200] = '\0';
    pages_long[199] = 'a';
    CHECK(test, origin_good(pages_long));
}

static void t_the_audience_is_64_small_hex_signs_and_its_own(ctest_t *test) {
    char text[66] = {0};
    CHECK(test, audience_good(GOOD_AUDIENCE));
    CHECK(test, !audience_good(OTHER_AUDIENCE) && !audience_good(KEYS_AUDIENCE_TEXT) && !audience_good(""));
    memcpy(text, GOOD_AUDIENCE, 63);
    CHECK(test, !audience_good(text));
    memcpy(text, GOOD_AUDIENCE, 64);
    text[64] = '0';
    CHECK(test, !audience_good(text));
    text[64] = '\0';
    text[63] = 'g';
    CHECK(test, !audience_good(text));
    text[63] = 'F';
    CHECK(test, !audience_good(text));
}

static void t_a_server_without_a_sign_in_has_no_page(ctest_t *test) {
    root_pages_lines lines = pages_good();
    root_pages_around around = {.issuer = {NULL, 0}};
    root_pages_verdict verdict = root_pages_judge(&lines, &around);
    CHECK_EQ_STR(test, verdict.problem == NULL ? "" : verdict.problem, "it needs a sign-in with ACCESS_ISSUER");
}

static uint32_t split(const char *text) {
    core_str_t rest = pages_text(text);
    root_pages_part part = {.place = 0};
    uint32_t seen = 0;
    uint32_t count = 0;
    while (count < PARTS && root_pages_link_next(&rest, &seen, &part)) parts[count++] = part;
    return count;
}

static bool link_good(const char *text) {
    return split(text) == 1 && parts[0].good;
}

static void t_the_four_link_names_are_known(ctest_t *test) {
    CHECK_EQ_U64(test, split("keys=https://a.example/;staff=https://b.example;shift_sheet=https://c.example/x?y=1;site=https://d.example"), 4);
    for (uint32_t index = 0; index < 4; index++) CHECK(test, parts[index].good && parts[index].name == index);
    CHECK(test, core_str_eq(parts[2].address, pages_text("https://c.example/x?y=1")));
    CHECK_EQ_STR(test, root_pages_link_names[0], "keys");
    CHECK_EQ_STR(test, root_pages_link_names[1], "staff");
    CHECK_EQ_STR(test, root_pages_link_names[2], "shift_sheet");
    CHECK_EQ_STR(test, root_pages_link_names[3], "site");
}

static void t_a_bad_link_leaves_the_others(ctest_t *test) {
    static const uint32_t names[] = {0, ROOT_PAGE_LINKS, 3, 3, ROOT_PAGE_LINKS, ROOT_PAGE_LINKS};
    CHECK_EQ_U64(test, split("keys=http://a.example;zz=https://b.example;site=https://d.example;site=https://e.example;;staff"), 6);
    for (uint32_t index = 0; index < 6; index++) {
        CHECK_EQ_U64(test, parts[index].good, index == 2);
        CHECK_EQ_U64(test, parts[index].name, names[index]);
        CHECK_EQ_U64(test, parts[index].place, index + 1u);
    }
    CHECK_EQ_U64(test, split(NULL), 0);
    CHECK_EQ_U64(test, split("keys=https://a.example,staff=https://b.example"), 1);
}

static void t_the_store_is_only_a_host(ctest_t *test) {
    static const char *const wrong[] = {"store=https://keys.example/", "store=https://keys.example/ui", "store=https://keys.example?a=1",
                                        "store=https://keys.example#top", "store:owner=https://keys.example/ui"};
    CHECK(test, link_good("store=https://keys.example") && link_good("store=https://keys.example:8443"));
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK(test, !link_good(wrong[index]) && parts[0].needs_origin);
    CHECK(test, !link_good("site=http://d.example/ui") && !parts[0].needs_origin);
}

static void t_a_link_holds_no_blank_and_no_quote(ctest_t *test) {
    static const char *const wrong[] = {"site=https://d.example/a b", "site=https://d.example/\"", "site=https://d.example/'",
                                        "site=https://d.example/`", "site=https://d.example/\\", "site=https://d.example/\x7f",
                                        "site=https://d.example/\xc3\xa9", "site=https://", "site=https:///x", "site= https://d.example",
                                        " site=https://d.example"};
    CHECK(test, link_good("site=https://d.example/a_b-c.d~e"));
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK(test, !link_good(wrong[index]));
}

static void t_a_link_names_nobody_before_its_host(ctest_t *test) {
    static const char *const wrong[] = {"site=https://name@d.example/x", "site=https://name:word@d.example/", "site=https://name@d.example",
                                        "site=https://good.example@d.example/x", "site=https://@d.example/"};
    CHECK(test, link_good("site=https://d.example/@name"));
    CHECK(test, link_good("site=https://d.example/x?mail=a@b"));
    CHECK(test, link_good("site=https://d.example?x=@e.example/"));
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK(test, !link_good(wrong[index]));
}

static void t_a_link_has_200_bytes_at_most(ctest_t *test) {
    memset(pages_long, 'a', sizeof pages_long - 1u);
    memcpy(pages_long, "site=https://d.example/", 23);
    pages_long[205] = '\0';
    CHECK(test, link_good(pages_long));
    pages_long[205] = 'a';
    pages_long[206] = '\0';
    CHECK(test, !link_good(pages_long));
}

static void t_the_note_has_1_to_80_printable_signs(ctest_t *test) {
    memset(pages_long, 'n', sizeof pages_long - 1u);
    pages_long[80] = '\0';
    CHECK(test, root_pages_note_sound(pages_text(pages_long)));
    pages_long[80] = 'n';
    pages_long[81] = '\0';
    CHECK(test, !root_pages_note_sound(pages_text(pages_long)));
    CHECK(test, root_pages_note_sound(pages_text("P")) && root_pages_note_sound(pages_text("Practice: nothing here is real.")));
    CHECK(test, !root_pages_note_sound(pages_text("")) && !root_pages_note_sound(pages_text(NULL)));
    CHECK(test, !root_pages_note_sound(pages_text("a\tb")) && !root_pages_note_sound(pages_text("\xc3\xa9")));
}

static uint8_t pages_need_of(core_str_t name) {
    return core_str_eq(name, pages_text("everyone")) ? 1 : ROOT_PAGE_NEED_NONE;
}

static void t_a_link_may_name_its_need_before_the_address(ctest_t *test) {
    static const char *const needs[] = {"owner", NULL, "", "a:b"};
    CHECK_EQ_U64(test, split("keys:owner=https://a.example/x:y=1;staff=https://b.example;site:=https://c.example;shift_sheet:a:b=https://d.example"), 4);
    for (uint32_t index = 0; index < 4; index++) {
        CHECK(test, parts[index].good && parts[index].has_need == (needs[index] != NULL));
        CHECK(test, core_str_eq(parts[index].need, pages_text(needs[index])));
    }
    CHECK(test, core_str_eq(parts[0].address, pages_text("https://a.example/x:y=1")));
    CHECK_EQ_U64(test, split("keys:owner=https://a.example;keys:everyone=https://b.example"), 2);
    CHECK(test, parts[0].good && !parts[1].good);
}

static void t_only_needs_that_the_program_knows_pass(ctest_t *test) {
    static const char *const known[] = {"keys=https://a.example", "keys:everyone=https://a.example;site=https://b.example", "zz", NULL,
                                        "site:everyone=http://left.out"};
    static const char *const unknown[] = {"keys:owner=https://a.example", "site=https://b.example;keys:=https://a.example",
                                          "keys:Everyone=https://a.example", "keys:everyone =https://a.example", "zz:owner=https://a.example"};
    for (size_t index = 0; index < sizeof known / sizeof known[0]; index++) CHECK(test, root_pages_needs_known(pages_text(known[index]), pages_need_of));
    for (size_t index = 0; index < sizeof unknown / sizeof unknown[0]; index++) {
        CHECK(test, !root_pages_needs_known(pages_text(unknown[index]), pages_need_of));
    }
    CHECK(test, root_pages_needs_known(pages_text("keys=https://a.example"), NULL));
    CHECK(test, !root_pages_needs_known(pages_text("keys:everyone=https://a.example"), NULL));
}

static void t_the_pages_of_several_blocks_are_chosen_by_one_word(ctest_t *test) {
    static const char *const unclear[] = {"", "ON", "On", "on ", "1", "yes", "onn", "offf"};
    CHECK_EQ_U64(test, root_pages_chosen(pages_text(NULL)), ROOT_PAGES_FIRST);
    CHECK_EQ_U64(test, root_pages_chosen(pages_text("off")), ROOT_PAGES_FIRST);
    CHECK_EQ_U64(test, root_pages_chosen(pages_text("on")), ROOT_PAGES_SWITCHED);
    for (size_t index = 0; index < sizeof unclear / sizeof unclear[0]; index++) {
        CHECK_EQ_U64(test, root_pages_chosen(pages_text(unclear[index])), ROOT_PAGES_UNCLEAR);
    }
}

CTEST_SUITE("rootpages_lines",
            {"a_link_may_name_its_need_before_the_address", t_a_link_may_name_its_need_before_the_address},
            {"only_needs_that_the_program_knows_pass", t_only_needs_that_the_program_knows_pass},
            {"the_pages_of_several_blocks_are_chosen_by_one_word", t_the_pages_of_several_blocks_are_chosen_by_one_word},
            {"a_viewer_is_one_client_id_and_not_a_service", t_a_viewer_is_one_client_id_and_not_a_service},
            {"three_good_lines_pass", t_three_good_lines_pass},
            {"the_three_lines_belong_together", t_the_three_lines_belong_together},
            {"the_port_is_1024_to_65535_and_free", t_the_port_is_1024_to_65535_and_free},
            {"the_origin_is_https_and_its_own", t_the_origin_is_https_and_its_own},
            {"an_origin_of_257_bytes_is_refused", t_an_origin_of_257_bytes_is_refused},
            {"the_audience_is_64_small_hex_signs_and_its_own", t_the_audience_is_64_small_hex_signs_and_its_own},
            {"a_server_without_a_sign_in_has_no_page", t_a_server_without_a_sign_in_has_no_page},
            {"the_four_link_names_are_known", t_the_four_link_names_are_known},
            {"a_bad_link_leaves_the_others", t_a_bad_link_leaves_the_others},
            {"the_store_is_only_a_host", t_the_store_is_only_a_host},
            {"a_link_holds_no_blank_and_no_quote", t_a_link_holds_no_blank_and_no_quote},
            {"a_link_names_nobody_before_its_host", t_a_link_names_nobody_before_its_host},
            {"a_link_has_200_bytes_at_most", t_a_link_has_200_bytes_at_most},
            {"the_note_has_1_to_80_printable_signs", t_the_note_has_1_to_80_printable_signs})
