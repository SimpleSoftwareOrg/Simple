#include <string.h>

#include "apps/club/clubd/tests/form_kit.h"
#include "apps/club/clubd/tests/keys_kit.h"
#include "ctest/ctest.h"

enum { KEY_LOOKS = 5, KEY_FOUND = 200 };

typedef struct key_run {
    page_kit_record record;
    uint8_t answers[KEY_LOOKS][SHA256_BYTES];
    uint16_t status[KEY_LOOKS];
    uint32_t sent;
} key_run;

static key_run linked;
static key_run seated;
static rootapp application;

static bool answer_kept(key_run *run, size_t place, uint16_t status) {
    run->status[place] = status;
    return status != 0 && sha256_of(keys_kit_reply, strlen(keys_kit_reply), run->answers[place]);
}

static uint16_t key_page(const char *start) {
    const keys_kit_ask ask = {start, "wrong_audience", "https://keys.example.org", NULL, ""};
    return keys_kit_ask_page(&ask);
}

static const char *key_take(key_run *run, const root_config *config) {
    memset(run, 0, sizeof *run);
    if (!keys_kit_start_with(config, keys_kit_lines) || !keys_kit_channel_ready()) return "it does not start";
    if (!answer_kept(run, 0, key_page("GET /keys"))) return "the page";
    if (!answer_kept(run, 1, key_page("GET /keys/list"))) return "the list";
    if (!answer_kept(run, 2, keys_kit_change("PUT", "", keys_kit_first))) return "a new key";
    if (!answer_kept(run, 3, key_page("GET /keys/list"))) return "the list after it";
    if (!keys_kit_post_due(1)) return "a post with the key";
    run->sent = keys_kit_sent.first_used;
    if (!answer_kept(run, 4, keys_kit_change("POST", "/remove", ""))) return "a key that goes";
    return page_kit_stop(&run->record) ? "served" : "it does not replay to the same states";
}

static void t_the_key_page_of_the_seated_club_asks_the_club_that_runs(ctest_t *test) {
    CHECK_EQ_STR(test, key_take(&linked, &clubd_root_config), "served");
    CHECK_EQ_STR(test, form_kit_seat(&application, &simple_application), "ready");
    CHECK_EQ_STR(test, key_take(&seated, &application.config), "served");
    for (size_t place = 0; place < KEY_LOOKS; place++) CHECK_EQ_U64(test, linked.status[place], KEY_FOUND);
    CHECK_EQ_U64(test, linked.sent, 1);
    CHECK(test, memcmp(&seated, &linked, sizeof linked) == 0);
}

CTEST_SUITE("club_file_keys",
            {"the_key_page_of_the_seated_club_asks_the_club_that_runs", t_the_key_page_of_the_seated_club_asks_the_club_that_runs})
