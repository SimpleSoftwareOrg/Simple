#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"

static core_str_t send_str(const char *words) {
    return core_str_from_cstr(words);
}

static uint32_t send_lines(const blockpage_kit *kit) {
    uint32_t count = 0;
    for (const char *letter = kit->lines; *letter != '\0'; letter++) count += *letter == '\n' ? 1 : 0;
    return count;
}

static blockpage_kit *send_page(void) {
    blockpage_kit *kit = blockpage_kit_begin(2);
    return blockpage_kit_write(kit) ? kit : NULL;
}

static void send_shown(blockpage_kit *kit, const char *surface) {
    kit->page.surfaces[0] = send_str(surface);
    kit->page.held[0] = blockpage_kit_build()->room;
    kit->page.surface_count = 1;
}

static void t_a_first_page_is_one_line(ctest_t *test) {
    blockpage_kit *kit = send_page();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    CHECK(test, send_lines(kit) == 1 && blockpage_kit_build()->how == SCREENFRAME_NEW);
    CHECK(test, blockpage_kit_shows(kit, "\"createSurface\":{\"surfaceId\":\"p1\""));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "nav/route"), "/");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/who"), "Signed in as Ash");
}

static void t_the_same_page_is_refreshed_path_by_path(ctest_t *test) {
    blockpage_kit *kit = send_page();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->page.stamp = send_str(blockpage_kit_stamp());
    send_shown(kit, "p7");
    kit->page.same = 1;
    kit->count = 3;
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_build()->how == SCREENFRAME_STAY && send_lines(kit) == 3);
    CHECK(test, blockpage_kit_shows(kit, "\"updateDataModel\":{\"surfaceId\":\"p7\",\"path\":\"/_\""));
    CHECK(test, blockpage_kit_shows(kit, "\"path\":\"/b2\"") && !blockpage_kit_shows(kit, "answers") && !blockpage_kit_shows(kit, "\"/nav\""));
    CHECK_EQ_STR(test, blockpage_kit_build()->surface, "p7");
}

static void t_another_stamp_makes_a_new_page(ctest_t *test) {
    blockpage_kit *kit = send_page();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    send_shown(kit, "p7");
    kit->page.same = 1;
    kit->page.stamp = send_str("0123456789abcdef");
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_build()->how == SCREENFRAME_NEW && send_lines(kit) == 2);
    CHECK_EQ_STR(test, blockpage_kit_build()->surface, "p8");
    CHECK(test, strstr(kit->lines, "createSurface") < strstr(kit->lines, "deleteSurface"));
}

static void t_a_page_below_lies_over_its_parent_while_both_fit(ctest_t *test) {
    blockpage_kit *kit = send_page();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    uint64_t own = blockpage_kit_build()->room.components;
    send_shown(kit, "p1");
    kit->page.parent = 1;
    kit->page.held[0].components = 512 - own;
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_build()->how == SCREENFRAME_OVER && send_lines(kit) == 1);
    CHECK_EQ_STR(test, blockpage_kit_build()->surface, "p2");
    kit->page.held[0].components = 513 - own;
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_build()->how == SCREENFRAME_NEW && send_lines(kit) == 2);
    CHECK(test, strstr(kit->lines, "deleteSurface") < strstr(kit->lines, "createSurface"));
}

static void t_two_pages_are_the_most_that_lie_over_each_other(ctest_t *test) {
    blockpage_kit *kit = send_page();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    send_shown(kit, "p1");
    kit->page.surfaces[1] = send_str("p2");
    kit->page.surface_count = 2;
    kit->page.parent = 2;
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_build()->how == SCREENFRAME_NEW && send_lines(kit) == 3);
    CHECK_EQ_STR(test, blockpage_kit_build()->surface, "p3");
    kit->page.surface_count = 3;
    CHECK(test, !blockpage_kit_write(kit));
}

static blockpage_kit *send_upper(void) {
    blockpage_kit *kit = send_page();
    if (kit == NULL) return NULL;
    send_shown(kit, "p1");
    kit->page.surfaces[1] = send_str("p2");
    kit->page.held[1] = kit->page.held[0];
    kit->page.surface_count = 2;
    kit->page.parent = 1;
    kit->page.same = 2;
    kit->page.stamp = send_str("0123456789abcdef");
    return kit;
}

static bool send_drops(const blockpage_kit *kit, const char *first, const char *second) {
    return send_lines(kit) == 2 && !blockpage_kit_shows(kit, "\"p1\"") && strstr(kit->lines, first) < strstr(kit->lines, second);
}

static void t_another_stamp_above_leaves_the_page_below(ctest_t *test) {
    blockpage_kit *kit = send_upper();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    uint64_t own = blockpage_kit_build()->room.components;
    CHECK(test, blockpage_kit_write(kit) && send_drops(kit, "createSurface", "deleteSurface"));
    CHECK_EQ_STR(test, blockpage_kit_build()->surface, "p3");
    CHECK_EQ_U64(test, blockpage_kit_build()->below, 1);
    CHECK(test, blockpage_kit_shows(kit, "\"deleteSurface\":{\"surfaceId\":\"p2\"}"));
    kit->page.held[0].components = 512 - own;
    CHECK(test, blockpage_kit_write(kit) && send_drops(kit, "deleteSurface", "createSurface"));
    kit->page.held[0].components = 513 - own;
    CHECK(test, blockpage_kit_write(kit) && send_lines(kit) == 3);
    CHECK_EQ_U64(test, blockpage_kit_build()->below, 0);
}

static void t_a_sibling_above_leaves_the_page_below(ctest_t *test) {
    blockpage_kit *kit = send_upper();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->page.same = 0;
    CHECK(test, blockpage_kit_write(kit) && send_drops(kit, "createSurface", "deleteSurface"));
    CHECK(test, blockpage_kit_build()->how == SCREENFRAME_NEW && blockpage_kit_shows(kit, "\"deleteSurface\":{\"surfaceId\":\"p2\"}"));
    CHECK_EQ_U64(test, blockpage_kit_build()->below, 1);
    kit->page.parent = 0;
    CHECK(test, blockpage_kit_write(kit) && send_lines(kit) == 3);
    CHECK_EQ_U64(test, blockpage_kit_build()->below, 0);
}

static void t_the_same_stamp_at_another_address_is_a_new_page(ctest_t *test) {
    blockpage_kit *kit = send_page();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->page.stamp = send_str(blockpage_kit_stamp());
    send_shown(kit, "p7");
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_build()->how == SCREENFRAME_NEW && send_lines(kit) == 2);
    CHECK_EQ_STR(test, blockpage_kit_build()->surface, "p8");
}

static void t_what_the_page_says_it_shows_must_be_sound(ctest_t *test) {
    blockpage_kit *kit = send_page();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    send_shown(kit, "page");
    CHECK(test, !blockpage_kit_write(kit));
    send_shown(kit, "p1");
    kit->page.same = 2;
    CHECK(test, !blockpage_kit_write(kit));
    kit->page.same = 0;
    kit->page.parent = 2;
    CHECK(test, !blockpage_kit_write(kit));
    kit->page.parent = 0;
    kit->page.stamp = send_str("0123456789abcde");
    CHECK(test, !blockpage_kit_write(kit));
    kit->page.stamp = (core_str_t){0};
    CHECK(test, blockpage_kit_write(kit));
}

CTEST_SUITE("blockpage_send", {"a_first_page_is_one_line", t_a_first_page_is_one_line},
            {"the_same_page_is_refreshed_path_by_path", t_the_same_page_is_refreshed_path_by_path},
            {"another_stamp_makes_a_new_page", t_another_stamp_makes_a_new_page},
            {"a_page_below_lies_over_its_parent_while_both_fit", t_a_page_below_lies_over_its_parent_while_both_fit},
            {"two_pages_are_the_most_that_lie_over_each_other", t_two_pages_are_the_most_that_lie_over_each_other},
            {"another_stamp_above_leaves_the_page_below", t_another_stamp_above_leaves_the_page_below},
            {"a_sibling_above_leaves_the_page_below", t_a_sibling_above_leaves_the_page_below},
            {"the_same_stamp_at_another_address_is_a_new_page", t_the_same_stamp_at_another_address_is_a_new_page},
            {"what_the_page_says_it_shows_must_be_sound", t_what_the_page_says_it_shows_must_be_sound})
