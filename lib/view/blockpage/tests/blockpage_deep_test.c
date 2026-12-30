#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { DEEP_BYTES = 8192, DEEP_ADDED_MOST = 12 };

typedef struct deep_case {
    const char *before;
    const char *after;
    const char *inside;
    uint32_t last;
    uint8_t reserved[4];
} deep_case;

static char deep_document[DEEP_BYTES];

static void deep_repeat(core_buf_t *out, const char *words, uint32_t times) {
    for (uint32_t time = 0; time < times; time++) core_buf_put_str(out, core_str_from_cstr(words));
}

static bool deep_begin(const deep_case *one, uint32_t added) {
    static char parts[DEEP_BYTES / 2];
    core_buf_t out;
    CORE_BUF_START(&out, parts);
    core_buf_put_str(&out, core_str_from_cstr("{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"sum\",\"list\"]},"
                                              "{\"id\":\"sum\",\"component\":\"Text\","));
    core_buf_put_str(&out, core_str_from_cstr(one->before));
    core_buf_put_str(&out, core_str_from_cstr("{\"@call\":\"formatNumber\",\"args\":{\"value\":"));
    deep_repeat(&out, "{\"@call\":\"juiAdd\",\"args\":{\"b\":1,\"a\":", added);
    core_buf_put_str(&out, core_str_from_cstr(one->inside));
    deep_repeat(&out, "}}", added);
    core_buf_put_str(&out, core_str_from_cstr(one->after));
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

static void deep_case_holds(ctest_t *test, const deep_case *one) {
    uint32_t last = 0;
    for (uint32_t added = 1; added <= DEEP_ADDED_MOST; added++) {
        CHECK(test, deep_begin(one, added));
        bool good = screendoc_kit_reasons(deep_document, "today")[0] == '\0';
        last = good ? added : last;
        CHECK(test, deep_shown() == good);
    }
    CHECK_EQ_U64(test, last, one->last);
    CHECK(test, strstr(screendoc_kit_reasons(deep_document, "today"), "part sum: goes more than 16 levels deep") != NULL);
}

static void t_the_deepest_part_that_is_good_is_drawn(ctest_t *test) {
    static const char text[] = "\"juiVerbatim\":true,\"text\":";
    static const char label[] = "\"text\":\"Sum\",\"@accessibility\":{\"label\":";
    static const char count[] = "{\"@call\":\"juiCount\",\"args\":{\"values\":{\"@path\":\"/nights/rows\"}}}";
    static const deep_case cases[] = {
        {.before = text, .after = "", .inside = "1", .last = 6},
        {.before = text, .after = "", .inside = count, .last = 5},
        {.before = label, .after = "}", .inside = "1", .last = 6},
        {.before = label, .after = "}", .inside = count, .last = 4},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) deep_case_holds(test, &cases[index]);
}

CTEST_SUITE("blockpage_deep", {"the_deepest_part_that_is_good_is_drawn", t_the_deepest_part_that_is_good_is_drawn})
