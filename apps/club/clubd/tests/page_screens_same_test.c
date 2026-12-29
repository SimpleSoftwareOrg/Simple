#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_screens_kit.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"

enum { SAME_TARGET_BYTES = 256 };

typedef struct same_look {
    const char *address;
    const char *token;
} same_look;

static const char SAME_VIEWER[] = "service_reader";
static const same_look same_looks[] = {{"/", "page02"},
                                       {"/nights", "page02"},
                                       {"/nights?try=1", "page02"},
                                       {"/nights?try=2", "page02"},
                                       {"/menu", "page02"},
                                       {"/knowhow", "page02"},
                                       {"/own/overview", "page02"},
                                       {"/own/overview?try=2", "page02"},
                                       {"/", SAME_VIEWER},
                                       {"/nights", SAME_VIEWER},
                                       {"/nights?try=1", SAME_VIEWER},
                                       {"/own/overview?try=2", SAME_VIEWER}};

enum { SAME_LOOKS = sizeof same_looks / sizeof same_looks[0] };

static const char same_lines[] = "PAGE_BLOCKS=on\nPAGE_PRESS=screens\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n";
static const char same_overview[] = "{\"name\":\"overview\",\"title\":\"Overview\",\"address\":\"/own/overview\",\"need\":[\"basic\"],"
                                    "\"menu\":{\"place\":3,\"icon\":\"calendarToday\"},\"blocks\":[{\"block\":\"coming\"}]}";
static uint8_t same_before[SAME_LOOKS][SHA256_BYTES];
static char same_mark[PAGE_KIT_REPLY_BYTES];
static core_str_t same_audience;

static bool same_start(void) {
    if (!page_kit_start(same_lines) || !page_kit_club()) return false;
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    same_audience = clubd_kit_sim.memory.pages.server.config.signin.site.token.audience;
    return true;
}

static bool same_get(const char *target, const char *token) {
    bool viewer = strcmp(token, SAME_VIEWER) == 0;
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = viewer ? hostsim_setting("audience") : same_audience;
    clubd_kit_sim.client_count = 0;
    uint32_t client = page_kit_ask(target, token);
    if (client == 0 || !page_kit_wait() || page_kit_status(client) != 200) return false;
    return hostsim_client_end(&clubd_kit_sim, client, hostsim_now(&clubd_kit_sim)) && page_kit_wait();
}

static bool same_answer(const same_look *look, uint8_t *digest) {
    static char target[SAME_TARGET_BYTES];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=1280&line=80", look->address);
    if (written <= 0 || (size_t)written >= sizeof target || !same_get(target, look->token)) return false;
    return sha256_of(page_kit_reply, strlen(page_kit_reply), digest);
}

static void same_remember(ctest_t *test) {
    for (size_t index = 0; index < SAME_LOOKS; index++) {
        CHECK_EQ_STR(test, same_answer(&same_looks[index], same_before[index]) ? "" : same_looks[index].address, "");
    }
    CHECK(test, same_get("/look?mark", "page02"));
    memcpy(same_mark, page_kit_reply, sizeof same_mark);
}

static void same_as_before(ctest_t *test) {
    for (size_t index = 0; index < SAME_LOOKS; index++) {
        uint8_t now[SHA256_BYTES] = {0};
        bool same = same_answer(&same_looks[index], now) && memcmp(now, same_before[index], sizeof now) == 0;
        CHECK_EQ_STR(test, same ? "" : same_looks[index].address, "");
    }
}

static void t_a_colleague_cannot_tell_that_something_is_tried(ctest_t *test) {
    CHECK(test, same_start());
    same_remember(test);
    CHECK_EQ_STR(test, page_screens_try_nights("earlier_nights", "Three nights", "basic") ? "tried" : keys_kit_reply, "tried");
    CHECK_EQ_STR(test, page_screens_try("page", "overview", same_overview) ? "tried" : keys_kit_reply, "tried");
    same_as_before(test);
    CHECK(test, same_get("/look?mark", "page02"));
    CHECK_EQ_STR(test, page_kit_reply, same_mark);
    CHECK(test, same_get("/", "page01") && page_screens_shows("/nights?try=1", "page01", "Three nights as a list"));
}

static void t_a_colleague_cannot_tell_that_a_kept_document_fits_no_more(ctest_t *test) {
    CHECK(test, same_start());
    same_remember(test);
    CHECK(test, page_screens_try_nights("earlier_nights", "Three nights", "basic") && page_screens_keep(1));
    CHECK(test, page_screens_kept_nights("{\"block\":\"coming\"}", 2, 0));
    CHECK(test, page_screens_spoil(SCREENBOOK_BLOCK, "earlier_nights", "calendar.upcoming"));
    CHECK(test, page_screens_spoil(SCREENBOOK_PAGE, "nights", "need"));
    same_as_before(test);
    CHECK(test, same_get("/", "page01") && page_screens_shows("/nights", "page01", "The stored page"));
    CHECK(test, page_kit_says("The stored block"));
}

CTEST_SUITE("page_screens_same",
            {"a_colleague_cannot_tell_that_something_is_tried", t_a_colleague_cannot_tell_that_something_is_tried},
            {"a_colleague_cannot_tell_that_a_kept_document_fits_no_more", t_a_colleague_cannot_tell_that_a_kept_document_fits_no_more}, )
