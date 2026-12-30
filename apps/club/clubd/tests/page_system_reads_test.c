#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_screens_kit.h"

enum { READS_ALL = 6, READS_DOCUMENT_BYTES = 1024 };

typedef struct reads_one {
    const char *name;
    const char *read;
    const char *fact;
} reads_one;

static const reads_one reads_all[READS_ALL] = {
    {"sys_now", "system.now", "open_count"},
    {"sys_asked", "system.requests", "today_count"},
    {"sys_out", "system.outside", "hour_ms_count"},
    {"sys_room", "system.room", "file_bytes_count"},
    {"sys_slow", "system.slowest", "times_count"},
    {"sys_full", "system.tables", "percent_count"},
};

static bool reads_tried(const reads_one *one, const char *need) {
    static const char form[] = "{\"name\":\"%s\",\"title\":\"%s\",\"says\":\"A test\",\"need\":[\"%s\"],"
                               "\"sources\":[{\"name\":\"told\",\"read\":\"%s\"}],"
                               "\"document\":[{\"id\":\"root\",\"component\":\"Column\",\"juiRows\":true,"
                               "\"children\":{\"path\":\"/told/rows\",\"componentId\":\"line\"}},"
                               "{\"id\":\"line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"juiKnown\",\"args\":{\"value\":"
                               "{\"@call\":\"formatNumber\",\"args\":{\"value\":{\"@path\":\"%s\"}}},\"otherwise\":\"not known\"}}}]}";
    static char document[READS_DOCUMENT_BYTES];
    int written = snprintf(document, sizeof document, form, one->name, one->name, need, one->read, one->fact);
    return written > 0 && (size_t)written < sizeof document && page_screens_try("block", one->name, document);
}

static bool reads_kept(void) {
    for (uint32_t index = 0; index < READS_ALL; index++) {
        if (!reads_tried(&reads_all[index], "owner") || !page_screens_keep(index + 1u)) return false;
    }
    return page_screens_kept_nights("{\"block\":\"sys_now\"},{\"block\":\"sys_asked\"},{\"block\":\"sys_out\"},{\"block\":\"sys_room\"},"
                                    "{\"block\":\"sys_slow\"},{\"block\":\"sys_full\"},"
                                    "{\"block\":\"earlier_nights\"}",
                                    READS_ALL + 1u, 0);
}

static void t_an_owner_gets_the_figures_and_nobody_else(ctest_t *test) {
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, reads_kept() ? "kept" : keys_kit_reply, "kept");
    for (uint32_t index = 0; index < READS_ALL; index++) {
        CHECK(test, page_screens_shows("/nights", "page01", reads_all[index].fact));
        CHECK_EQ_STR(test, page_kit_says("could not be read") ? reads_all[index].read : "", "");
        CHECK(test, page_screens_shows("/nights", "page02", "Earlier nights"));
        CHECK_EQ_STR(test, page_kit_says(reads_all[index].fact) ? reads_all[index].read : "", "");
    }
}

static void t_a_block_for_everybody_does_not_open_them(ctest_t *test) {
    CHECK(test, page_screens_start());
    for (uint32_t index = 0; index < READS_ALL; index++) CHECK_EQ_STR(test, reads_tried(&reads_all[index], "basic") ? reads_all[index].read : "", "");
}

CTEST_SUITE("page_system_reads",
            {"an_owner_gets_the_figures_and_nobody_else", t_an_owner_gets_the_figures_and_nobody_else},
            {"a_block_for_everybody_does_not_open_them", t_a_block_for_everybody_does_not_open_them})
