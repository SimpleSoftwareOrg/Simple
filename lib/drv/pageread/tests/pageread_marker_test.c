#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageread/tests/kit.h"


static const char url[] = "https://form.test.example/new";
static const char marker[] = "Zyxmarker";
static const char page[] =
    "{\"role\":\"text\",\"name\":\"Zyxmarker Member\",\"box\":[9,9,200,30]}\n"
    "{\"role\":\"entry\",\"name\":\"Title\",\"box\":[9,60,200,30],\"enabled\":true,\"text\":\"Zyxmarker\"}\n"
    "{\"role\":\"link\",\"name\":\"Who\",\"box\":[9,90,200,30],\"enabled\":true,"
    "\"to\":\"https://form.test.example/Zyxmarker\"}\n";
static unsigned char file_bytes[KIT_EVENT_DATA];
static ports_kfs_dirent_t listing[32];

static bool marker_in(const void *bytes, size_t len) {
    const unsigned char *held = bytes;
    size_t want = strlen(marker);
    for (size_t pos = 0u; pos + want <= len; pos++) {
        if (memcmp(held + pos, marker, want) == 0) {
            return true;
        }
    }
    return false;
}

static size_t marker_files(ctest_t *test, simfs_t *files, size_t *read_bytes) {
    ports_kfs_t port = simfs_port(files);
    uint32_t count = 0u;
    bool more = false;
    size_t found = 0u;
    CHECK_EQ_I64(test, port.ops->list(port.ctx, core_str_from_cstr(""), (ports_kfs_page_t){listing, 32u, &count, &more}), PORTS_KFS_OK);
    CHECK(test, count > 0u && !more);
    for (size_t index = 0u; index < count; index++) {
        size_t len = 0u;
        core_str_t name = {listing[index].name, listing[index].name_len};
        CHECK_EQ_I64(test, port.ops->read_all(port.ctx, name, (ports_room_t){file_bytes, sizeof file_bytes}, &len), PORTS_KFS_OK);
        found += marker_in(file_bytes, len) ? 1u : 0u;
        *read_bytes += len;
    }
    return found;
}

static void marker_stays_out(ctest_t *test) {
    size_t read_bytes = 0u;
    pageread_kit_reset();
    CHECK(test, pageread_kit_start());
    static kit_ask equal;
    equal = pageread_kit_question(PAGEREAD_KIND_EQUAL, PAGETREE_ROLE_ENTRY, "Title");
    equal.text = "another text";
    equal.text_len = 12u;
    CHECK_EQ_U64(test, pageread_kit_judge(&equal, url, page), PAGEREAD_NO);
    CHECK_EQ_U64(test, pageread_kit_judge(&equal, "https://form.test.example/Zyxmarker", page),
                 PAGEREAD_WRONG_ADDRESS);
    CHECK_EQ_U64(test, marker_files(test, &pageread_kit.event_fs, &read_bytes), 0u);
    CHECK(test, read_bytes > 200u);
    CHECK_EQ_U64(test, marker_files(test, &pageread_kit.blob_fs, &read_bytes), 0u);
    CHECK(test, !marker_in(&pageread_kit.driver, sizeof pageread_kit.driver));
}

static void marker_wiped_on_every_end(ctest_t *test) {
    pageread_kit_reset();
    CHECK(test, pageread_kit_start());
    static kit_ask ask;
    ask = pageread_kit_question(PAGEREAD_KIND_LOCATE, PAGETREE_ROLE_LINK, "Who");
    CHECK(test, pageread_kit_ask_now(&ask, 1u));
    CHECK(test, pageread_kit_say_page(pageread_kit_number(), url, page));
    pageread_kit.reader.inbound_len -= 20u;
    pageread_kit_turn();
    CHECK(test, marker_in(&pageread_kit.driver, sizeof pageread_kit.driver));
    CHECK(test, pageread_kit_cancel());
    CHECK(test, !marker_in(&pageread_kit.driver, sizeof pageread_kit.driver));
}

CTEST_SUITE("pageread_marker",
            {"marker_stays_out", marker_stays_out},
            {"marker_wiped_on_every_end", marker_wiped_on_every_end})
