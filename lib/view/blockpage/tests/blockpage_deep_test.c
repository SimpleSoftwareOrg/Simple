#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { DEEP_BYTES = 8192, DEEP_ADDED_MOST = 12, DEEP_ADDED_LAST = 6 };

static char deep_document[DEEP_BYTES];

static void deep_repeat(core_buf_t *out, const char *words, uint32_t times) {
    for (uint32_t time = 0; time < times; time++) core_buf_put_str(out, core_str_from_cstr(words));
}

static bool deep_begin(uint32_t added) {
    static char parts[DEEP_BYTES / 2];
    core_buf_t out;
    CORE_BUF_START(&out, parts);
    core_buf_put_str(&out, core_str_from_cstr("{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"sum\",\"list\"]},"
                                              "{\"id\":\"sum\",\"component\":\"Text\",\"juiVerbatim\":true,"
                                              "\"text\":{\"@call\":\"formatNumber\",\"args\":{\"value\":"));
    deep_repeat(&out, "{\"@call\":\"juiAdd\",\"args\":{\"b\":1,\"a\":", added);
    core_buf_put_str(&out, core_str_from_cstr("1"));
    deep_repeat(&out, "}}", added);
    core_buf_put_str(&out, core_str_from_cstr("}}},{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\","
                                              "\"componentId\":\"night\"}},"
                                              "{\"id\":\"night\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}"));
    if (core_buf_overflow(&out)) return false;
    const char *made = screendoc_kit_small("\"nights\":{\"read\":\"diary.upcoming\"}", core_buf_cstr(&out));
    size_t bytes = strlen(made) + 1;
    if (bytes > sizeof deep_document) return false;
    memcpy(deep_document, made, bytes);
    return true;
}

static bool deep_shown(void) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->documents[0] = deep_document;
    return blockpage_kit_write(kit) && blockpage_kit_part(kit, "b1__sum") != NULL;
}

static void t_the_deepest_part_that_is_good_is_drawn(ctest_t *test) {
    uint32_t last = 0;
    for (uint32_t added = 1; added <= DEEP_ADDED_MOST; added++) {
        CHECK(test, deep_begin(added));
        bool good = screendoc_kit_reasons(deep_document, "today")[0] == '\0';
        last = good ? added : last;
        CHECK(test, deep_shown() == good);
    }
    CHECK_EQ_U64(test, last, DEEP_ADDED_LAST);
    CHECK(test, strstr(screendoc_kit_reasons(deep_document, "today"), "deep") != NULL);
}

CTEST_SUITE("blockpage_deep", {"the_deepest_part_that_is_good_is_drawn", t_the_deepest_part_that_is_good_is_drawn})
