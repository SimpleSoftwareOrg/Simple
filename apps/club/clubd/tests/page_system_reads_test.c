#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "apps/club/clubd/tests/page_screens_kit.h"
#include "systems/front/shared/watchbook/tests/watchbook_kit.h"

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

static bool reads_page_pressed(void) {
    static const char press[] = "{\"tap\":\"screens.keep\",\"fields\":{\"number\":\"2\"},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}";
    if (page_ask_send(press, "page01") != 200 || !page_ask_read_number(page_ask_number)) return false;
    page_ask_pass(PAGE_ASK_WAIT_MS);
    return page_ask_yes(page_ask_number, "page01") == 200;
}

static bool reads_page_kept(void) {
    static const char page[] = "{\"name\":\"system\",\"title\":\"System\",\"address\":\"/system\",\"says\":\"How the program is doing\","
                               "\"need\":[\"owner\"],\"menu\":{\"place\":12,\"icon\":\"settings\"},\"blocks\":[{\"block\":\"sys_now\"}]}";
    return reads_tried(&reads_all[0], "owner") && page_screens_keep(1) && page_screens_try("page", "system", page) && reads_page_pressed();
}

static watchbook_state *reads_alarms(void) {
    uint32_t bytes = 0;
    const void *book = hostsim_state(&clubd_kit_sim, CLUB_FRONT, "notify.watch", &bytes);
    return bytes == sizeof(watchbook_state) ? (watchbook_state *)(uintptr_t)book : NULL;
}

static void reads_two_alarms(watchbook_state *book) {
    const int64_t now_us = hostsim_wall_ms(&clubd_kit_sim) * INT64_C(1000);
    watchbook_kit_tell(book, &(watchbook_told){.kind = NOTIFY_WATCH_BEGAN, .rule = NOTIFY_WATCH_TURN, .time_us = now_us, .subject = ""});
    watchbook_kit_tell(book, &(watchbook_told){.kind = NOTIFY_WATCH_BEGAN, .rule = NOTIFY_WATCH_OFFLINE, .time_us = now_us, .subject = ""});
}

static void t_an_open_alarm_marks_the_menu_of_the_owners(ctest_t *test) {
    static const page_screens_look_case well[] = {{"/nights", "page01", "/system", "badge__"}};
    static const page_screens_look_case alarm[] = {
        {"/nights", "page01", "\"badge__", "Some of this could not be read"},
        {"/system", "page01", "\"badge__", "Some of this could not be read"},
        {"/nights", "page02", "Earlier nights", "badge__"},
        {"/nights", "page02", "Earlier nights", "/system"},
    };
    CHECK(test, page_ask_start("PAGE_BLOCKS=on\nPAGE_PRESS=screens\nPAGE_OFF=system-on\n"));
    CHECK_EQ_STR(test, reads_page_kept() ? "kept" : keys_kit_reply, "kept");
    page_screens_all(test, well, sizeof well / sizeof well[0]);
    CHECK(test, reads_alarms() != NULL);
    if (reads_alarms() == NULL) return;
    reads_two_alarms(reads_alarms());
    CHECK_EQ_U64(test, reads_alarms()->open_count, 2);
    page_screens_all(test, alarm, sizeof alarm / sizeof alarm[0]);
}

CTEST_SUITE("page_system_reads",
            {"an_owner_gets_the_figures_and_nobody_else", t_an_owner_gets_the_figures_and_nobody_else},
            {"a_block_for_everybody_does_not_open_them", t_a_block_for_everybody_does_not_open_them},
            {"an_open_alarm_marks_the_menu_of_the_owners", t_an_open_alarm_marks_the_menu_of_the_owners})
