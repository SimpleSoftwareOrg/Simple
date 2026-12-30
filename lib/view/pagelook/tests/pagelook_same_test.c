#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/view/pagelook/tests/pagelook_kit.h"

enum { SAME_BYTES = 16, SAME_HEX = SAME_BYTES * 2 + 1, SAME_LOW = 15, SAME_HALF = 4 };

static const char *same_sum(look_kit *kit) {
    static const char letters[] = "0123456789abcdef";
    static char hex[SAME_HEX];
    uint8_t sum[SHA256_BYTES] = {0};
    if (look_kit_run(kit, PAGELOOK_ARENA_BYTES) != PAGELOOK_DONE) return "broken";
    core_str_t lines = core_buf_str(&kit->lines);
    if (!sha256_of(lines.ptr, lines.len, sum)) return "no sum";
    for (size_t index = 0; index < SAME_BYTES; index++) {
        hex[index * 2] = letters[sum[index] >> SAME_HALF];
        hex[index * 2 + 1] = letters[sum[index] & SAME_LOW];
    }
    return hex;
}

static void t_an_ordinary_page_is_the_same_bytes(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    CHECK_EQ_STR(test, same_sum(kit), "c5075783e55b002bb2732ae4493f36c4");
    kit->ask.held = true;
    CHECK_EQ_STR(test, same_sum(kit), "99ce3f6497f774c17e6145cd1a281350");
}

static void t_a_page_with_words_to_clean_is_the_same_bytes(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->reads[KIT_NEXT].title = "Fern\u200b \U0001f389\tand\u202e \u0424\u0435\u043d\u0435\u0440";
    kit->reads[KIT_NIGHTS].title = "Lantern \xff Night";
    CHECK_EQ_STR(test, same_sum(kit), "5d7eaae407a8058edf4d0e674d3eae8c");
}

static void t_a_shortened_page_is_the_same_bytes(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->reads[KIT_NIGHTS].count = 90;
    CHECK_EQ_STR(test, same_sum(kit), "7d960a83d73019644b73d9f307172bb6");
    kit->page.next_answered = true;
    kit->ask.after_source = core_str_from_cstr("nights");
    kit->ask.after = core_str_from_cstr("n5");
    kit->reads[KIT_NIGHTS].before = 40;
    CHECK_EQ_STR(test, same_sum(kit), "d9a379ca80b9bbae1095425092dcb8fd");
}

static void t_a_page_of_failed_denied_and_empty_sources_is_the_same_bytes(ctest_t *test) {
    look_kit *kit = pagelook_look_kit_begin();
    kit->reads[KIT_NEXT].state = PAGELOOK_DENIED;
    kit->reads[KIT_NIGHTS].state = PAGELOOK_FAILED;
    CHECK_EQ_STR(test, same_sum(kit), "ab40db2edef7b53d990fabe8f164c452");
    kit->reads[KIT_NEXT].state = kit->reads[KIT_NIGHTS].state = PAGELOOK_READ;
    kit->reads[KIT_NEXT].count = kit->reads[KIT_NIGHTS].count = 0;
    CHECK_EQ_STR(test, same_sum(kit), "8fdd6ac280deec7acfd3bd47c66e243a");
}

CTEST_SUITE("pagelook_same", {"an_ordinary_page_is_the_same_bytes", t_an_ordinary_page_is_the_same_bytes},
            {"a_page_with_words_to_clean_is_the_same_bytes", t_a_page_with_words_to_clean_is_the_same_bytes},
            {"a_shortened_page_is_the_same_bytes", t_a_shortened_page_is_the_same_bytes},
            {"a_page_of_failed_denied_and_empty_sources_is_the_same_bytes", t_a_page_of_failed_denied_and_empty_sources_is_the_same_bytes})
