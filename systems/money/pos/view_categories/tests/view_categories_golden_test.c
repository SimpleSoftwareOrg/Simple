#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_categories/tests/view_categories_bench.h"

enum { GOLDEN_FIRST_GROUP = 100 };

static const char *const golden_sixty_four_lines[] = {
    "64 categories.",
    "100 | C00 | 0 on sale, 0 retired | no defaults | order 0 | no stand | on the POS | empty",
    "101 | C01 | 0 on sale, 0 retired | no defaults | order 1 | no stand | on the POS | empty",
    "102 | C02 | 0 on sale, 0 retired | no defaults | order 2 | no stand | on the POS | empty",
    "103 | C03 | 0 on sale, 0 retired | no defaults | order 3 | no stand | on the POS | empty",
    "104 | C04 | 0 on sale, 0 retired | no defaults | order 4 | no stand | on the POS | empty",
    "105 | C05 | 0 on sale, 0 retired | no defaults | order 5 | no stand | on the POS | empty",
    "106 | C06 | 0 on sale, 0 retired | no defaults | order 6 | no stand | on the POS | empty",
    "107 | C07 | 0 on sale, 0 retired | no defaults | order 7 | no stand | on the POS | empty",
    "108 | C08 | 0 on sale, 0 retired | no defaults | order 8 | no stand | on the POS | empty",
    "109 | C09 | 0 on sale, 0 retired | no defaults | order 9 | no stand | on the POS | empty",
    "110 | C10 | 0 on sale, 0 retired | no defaults | order 10 | no stand | on the POS | empty",
    "111 | C11 | 0 on sale, 0 retired | no defaults | order 11 | no stand | on the POS | empty",
    "112 | C12 | 0 on sale, 0 retired | no defaults | order 12 | no stand | on the POS | empty",
    "113 | C13 | 0 on sale, 0 retired | no defaults | order 13 | no stand | on the POS | empty",
    "114 | C14 | 0 on sale, 0 retired | no defaults | order 14 | no stand | on the POS | empty",
    "115 | C15 | 0 on sale, 0 retired | no defaults | order 15 | no stand | on the POS | empty",
    "116 | C16 | 0 on sale, 0 retired | no defaults | order 16 | no stand | on the POS | empty",
    "117 | C17 | 0 on sale, 0 retired | no defaults | order 17 | no stand | on the POS | empty",
    "118 | C18 | 0 on sale, 0 retired | no defaults | order 18 | no stand | on the POS | empty",
    "119 | C19 | 0 on sale, 0 retired | no defaults | order 19 | no stand | on the POS | empty",
    "120 | C20 | 0 on sale, 0 retired | no defaults | order 20 | no stand | on the POS | empty",
    "121 | C21 | 0 on sale, 0 retired | no defaults | order 21 | no stand | on the POS | empty",
    "122 | C22 | 0 on sale, 0 retired | no defaults | order 22 | no stand | on the POS | empty",
    "123 | C23 | 0 on sale, 0 retired | no defaults | order 23 | no stand | on the POS | empty",
    "124 | C24 | 0 on sale, 0 retired | no defaults | order 24 | no stand | on the POS | empty",
    "125 | C25 | 0 on sale, 0 retired | no defaults | order 25 | no stand | on the POS | empty",
    "126 | C26 | 0 on sale, 0 retired | no defaults | order 26 | no stand | on the POS | empty",
    "127 | C27 | 0 on sale, 0 retired | no defaults | order 27 | no stand | on the POS | empty",
    "128 | C28 | 0 on sale, 0 retired | no defaults | order 28 | no stand | on the POS | empty",
    "129 | C29 | 0 on sale, 0 retired | no defaults | order 29 | no stand | on the POS | empty",
    "130 | C30 | 0 on sale, 0 retired | no defaults | order 30 | no stand | on the POS | empty",
    "131 | C31 | 0 on sale, 0 retired | no defaults | order 31 | no stand | on the POS | empty",
    "132 | C32 | 0 on sale, 0 retired | no defaults | order 32 | no stand | on the POS | empty",
    "133 | C33 | 0 on sale, 0 retired | no defaults | order 33 | no stand | on the POS | empty",
    "134 | C34 | 0 on sale, 0 retired | no defaults | order 34 | no stand | on the POS | empty",
    "135 | C35 | 0 on sale, 0 retired | no defaults | order 35 | no stand | on the POS | empty",
    "136 | C36 | 0 on sale, 0 retired | no defaults | order 36 | no stand | on the POS | empty",
    "137 | C37 | 0 on sale, 0 retired | no defaults | order 37 | no stand | on the POS | empty",
    "138 | C38 | 0 on sale, 0 retired | no defaults | order 38 | no stand | on the POS | empty",
    "139 | C39 | 0 on sale, 0 retired | no defaults | order 39 | no stand | on the POS | empty",
    "140 | C40 | 0 on sale, 0 retired | no defaults | order 40 | no stand | on the POS | empty",
    "141 | C41 | 0 on sale, 0 retired | no defaults | order 41 | no stand | on the POS | empty",
    "142 | C42 | 0 on sale, 0 retired | no defaults | order 42 | no stand | on the POS | empty",
    "143 | C43 | 0 on sale, 0 retired | no defaults | order 43 | no stand | on the POS | empty",
    "144 | C44 | 0 on sale, 0 retired | no defaults | order 44 | no stand | on the POS | empty",
    "145 | C45 | 0 on sale, 0 retired | no defaults | order 45 | no stand | on the POS | empty",
    "146 | C46 | 0 on sale, 0 retired | no defaults | order 46 | no stand | on the POS | empty",
    "147 | C47 | 0 on sale, 0 retired | no defaults | order 47 | no stand | on the POS | empty",
    "148 | C48 | 0 on sale, 0 retired | no defaults | order 48 | no stand | on the POS | empty",
    "149 | C49 | 0 on sale, 0 retired | no defaults | order 49 | no stand | on the POS | empty",
    "150 | C50 | 0 on sale, 0 retired | no defaults | order 50 | no stand | on the POS | empty",
    "151 | C51 | 0 on sale, 0 retired | no defaults | order 51 | no stand | on the POS | empty",
    "152 | C52 | 0 on sale, 0 retired | no defaults | order 52 | no stand | on the POS | empty",
    "153 | C53 | 0 on sale, 0 retired | no defaults | order 53 | no stand | on the POS | empty",
    "154 | C54 | 0 on sale, 0 retired | no defaults | order 54 | no stand | on the POS | empty",
    "155 | C55 | 0 on sale, 0 retired | no defaults | order 55 | no stand | on the POS | empty",
    "156 | C56 | 0 on sale, 0 retired | no defaults | order 56 | no stand | on the POS | empty",
    "157 | C57 | 0 on sale, 0 retired | no defaults | order 57 | no stand | on the POS | empty",
    "158 | C58 | 0 on sale, 0 retired | no defaults | order 58 | no stand | on the POS | empty",
    "159 | C59 | 0 on sale, 0 retired | no defaults | order 59 | no stand | on the POS | empty",
    "160 | C60 | 0 on sale, 0 retired | no defaults | order 60 | no stand | on the POS | empty",
    "161 | C61 | 0 on sale, 0 retired | no defaults | order 61 | no stand | on the POS | empty",
    "162 | C62 | 0 on sale, 0 retired | no defaults | order 62 | no stand | on the POS | empty",
    "163 | C63 | 0 on sale, 0 retired | no defaults | order 63 | no stand | on the POS | empty",
};

static bool view_categories_golden_seed_sync(void) {
    vc_category_spec refused_why = {.change = 3, .rev = 1, .group = VC_HOT, .order = 4, .kind = POS_CHANGE_UPDATE,
                                    .mask = POS_CATEGORY_FIELD_ORDER};
    vc_category_spec refused_bare = {.change = 4, .rev = 1, .group = VC_SOFT, .order = 5, .kind = POS_CHANGE_UPDATE,
                                     .mask = POS_CATEGORY_FIELD_ORDER};
    return vc_listed_menu() && vc_local_category(1, 2, "Patio") &&
           vc_local_category(2, 3, "Rooftop") && vc_category_held(2, "Till timed out") &&
           vc_category_update(&refused_why) && vc_category_failed(3, "Duplicate label") &&
           vc_category_update(&refused_bare) && vc_category_failed(4, "");
}

static void view_categories_golden_sync_words_and_local(ctest_t *test) {
    static const char rooftop[] =
        "new-3 | Rooftop | 0 on sale, 0 retired | no defaults | order 0 | no stand | "
        "change waiting: Till timed out; checking whether the category is there before sending it again | empty";
    const char *const lines[] = {
        "7 categories.",
        "5 | Cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 3 | no stand | on the POS",
        "7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 4 | no stand | last change failed: Duplicate label",
        "new-2 | Patio | 0 on sale, 0 retired | no defaults | order 0 | no stand | change waiting | empty",
        rooftop,
        "9 | Soft drinks | 1 on sale, 1 retired | defaults: tax group 2, unit 1 | order 5 | no stand | last change failed: no reason given",
        "15 | Specials | 0 on sale, 0 retired | no defaults | order 9 | no stand | on the POS | empty",
        "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 7 | stand Door printer | on the POS",
    };
    CHECK(test, view_categories_golden_seed_sync());
    CHECK(test, vc_lists_categories(vc_joined(lines, 8)));
}

static void view_categories_golden_orders_empty_and_unnamed(ctest_t *test) {
    const char *const lines[] = {
        "4 categories.",
        "20 | (no name) | 0 on sale, 0 retired | no defaults | order - | stand - | - | empty",
        "21 | Minus | 0 on sale, 0 retired | no defaults | order -5 | no stand | on the POS | empty",
        "22 | Plain | 0 on sale, 0 retired | no defaults | order - | stand - | - | empty",
        "23 | Zero | 0 on sale, 0 retired | no defaults | order 0 | no stand | on the POS | empty",
    };
    CHECK(test, vc_reset() && vc_group(20, "") && vc_group(21, "Minus") && vc_category_listed(21, -5));
    CHECK(test, vc_group(22, "Plain") && vc_group(23, "Zero") && vc_category_listed(23, 0));
    CHECK(test, vc_lists_categories(vc_joined(lines, 5)));
}

static void view_categories_golden_gone_category_omitted(ctest_t *test) {
    const char *const lines[] = {
        "4 categories.",
        "5 | Cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 3 | no stand | on the POS",
        "7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 4 | no stand | on the POS",
        "9 | Soft drinks | 1 on sale, 1 retired | defaults: tax group 2, unit 1 | order 5 | no stand | on the POS",
        "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 7 | stand Door printer | on the POS",
    };
    pos_group_id gone = {.group = VC_SPECIALS};
    CHECK(test, vc_listed_menu() && vc_fold(POS_CATEGORY_GONE, &gone, sizeof gone));
    CHECK(test, vc_lists_categories(vc_joined(lines, 5)));
}

static void view_categories_golden_moved_product_updates_counts(ctest_t *test) {
    const char *const lines[] = {
        "5 categories.",
        "5 | Cocktails | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 3 | no stand | on the POS",
        "7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 4 | no stand | on the POS",
        "9 | Soft drinks | 1 on sale, 1 retired | defaults: tax group 2, unit 1 | order 5 | no stand | on the POS",
        "15 | Specials | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 9 | no stand | on the POS",
        "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 7 | stand Door printer | on the POS",
    };
    CHECK(test, vc_listed_menu() && vc_item(17, 650, VC_SPECIALS, "Gin tonic"));
    CHECK(test, vc_lists_categories(vc_joined(lines, 6)));
}

static void view_categories_golden_product_names_absent_category(ctest_t *test) {
    const char *const lines[] = {
        "1 category.",
        "5 | Cocktails | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 3 | no stand | on the POS",
    };
    CHECK(test, vc_reset() && vc_group(VC_COCKTAILS, "Cocktails") && vc_category_listed(VC_COCKTAILS, 3));
    CHECK(test, vc_item(50, 400, VC_COCKTAILS, "Spritz") && vc_item(51, 300, 99, "Orphan"));
    CHECK(test, vc_lists_categories(vc_joined(lines, 2)));
}

static void view_categories_golden_unread_menu(ctest_t *test) {
    CHECK(test, vc_reset());
    CHECK(test, vc_lists_categories("0 categories. The POS menu has not been read yet."));
}

static void view_categories_golden_sixty_four_categories(ctest_t *test) {
    char name[4] = "C00";
    CHECK(test, vc_reset());
    for (uint32_t index = 0; index < POS_GROUPS_CAP; index++) {
        name[1] = (char)('0' + index / 10u);
        name[2] = (char)('0' + index % 10u);
        CHECK(test, vc_group(GOLDEN_FIRST_GROUP + index, name) && vc_category_listed(GOLDEN_FIRST_GROUP + index, (int32_t)index));
    }
    CHECK(test, vc_lists_categories(vc_joined(golden_sixty_four_lines, 65)));
}

CTEST_SUITE("view_categories_golden",
            {"sync_words_and_local", view_categories_golden_sync_words_and_local},
            {"orders_empty_and_unnamed", view_categories_golden_orders_empty_and_unnamed},
            {"gone_category_omitted", view_categories_golden_gone_category_omitted},
            {"moved_product_updates_counts", view_categories_golden_moved_product_updates_counts},
            {"product_names_absent_category", view_categories_golden_product_names_absent_category},
            {"unread_menu", view_categories_golden_unread_menu},
            {"sixty_four_categories", view_categories_golden_sixty_four_categories})
