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
    look_kit *kit = look_kit_begin();
    CHECK_EQ_STR(test, same_sum(kit), "01b4db618a8fec43bf844b2eb64585fa");
    kit->ask.held = true;
    CHECK_EQ_STR(test, same_sum(kit), "f8e2c0a9c8fc8c1fac8a897447b70cd3");
}

static void t_a_page_with_words_to_clean_is_the_same_bytes(ctest_t *test) {
    look_kit *kit = look_kit_begin();
    kit->reads[KIT_NEXT].title = "Fern\u200b \U0001f389\tand\u202e \u0424\u0435\u043d\u0435\u0440";
    kit->reads[KIT_NIGHTS].title = "Lantern \xff Night";
    CHECK_EQ_STR(test, same_sum(kit), "8b065b9e75664cb024d90a68191fe80d");
}

static void t_a_shortened_page_is_the_same_bytes(ctest_t *test) {
    look_kit *kit = look_kit_begin();
    kit->reads[KIT_NIGHTS].count = 90;
    CHECK_EQ_STR(test, same_sum(kit), "a8f8fbb852c4591a3172a2456cdb6df2");
    kit->page.next_answered = true;
    kit->ask.after_source = core_str_from_cstr("nights");
    kit->ask.after = core_str_from_cstr("n5");
    kit->reads[KIT_NIGHTS].before = 40;
    CHECK_EQ_STR(test, same_sum(kit), "c8ac6fe6b051f4764927a97569114af7");
}

static void t_a_page_of_failed_denied_and_empty_sources_is_the_same_bytes(ctest_t *test) {
    look_kit *kit = look_kit_begin();
    kit->reads[KIT_NEXT].state = PAGELOOK_DENIED;
    kit->reads[KIT_NIGHTS].state = PAGELOOK_FAILED;
    CHECK_EQ_STR(test, same_sum(kit), "9808b236be25c0a52ed369056d4579af");
    kit->reads[KIT_NEXT].state = kit->reads[KIT_NIGHTS].state = PAGELOOK_READ;
    kit->reads[KIT_NEXT].count = kit->reads[KIT_NIGHTS].count = 0;
    CHECK_EQ_STR(test, same_sum(kit), "7e63da460bc089be409be871ec095cd1");
}

CTEST_SUITE("pagelook_same", {"an_ordinary_page_is_the_same_bytes", t_an_ordinary_page_is_the_same_bytes},
            {"a_page_with_words_to_clean_is_the_same_bytes", t_a_page_with_words_to_clean_is_the_same_bytes},
            {"a_shortened_page_is_the_same_bytes", t_a_shortened_page_is_the_same_bytes},
            {"a_page_of_failed_denied_and_empty_sources_is_the_same_bytes", t_a_page_of_failed_denied_and_empty_sources_is_the_same_bytes})
