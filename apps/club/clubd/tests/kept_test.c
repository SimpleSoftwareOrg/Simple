#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"
#include "lib/mod/mcpserve/mcpserve.h"

enum { ANSWER_MAX = 262144, LIST_CAP = 16, ASKS = 3 };

static const char TOOLS_LIST[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}";
static char first[ANSWER_MAX];
static uint32_t first_len;
static ports_kfs_dirent_t listing[LIST_CAP];
static _Alignas(16) unsigned char blob_store[CLUB_DISK_STORE_BYTES];

static bool serving_with_room(void) {
    hostsim_config given = {.root = &clubd_root_config};
    uint64_t room = club_disk_bytes(&clubd_root_config);
    size_t storage = simfs_storage_bytes(HOSTSIM_BLOB_FILES, (size_t)room);
    if (room == 0 || storage == 0 || storage > sizeof blob_store) return false;
    given.blobs = (hostsim_place){.storage = blob_store, .storage_bytes = storage, .data_bytes = (size_t)room};
    if (!club_disk_ready(&given) || !hostsim_init(&clubd_kit_sim, &given)) return false;
    if (hostsim_serve_keys(&clubd_kit_sim) != 1) return false;
    return hostsim_start(&clubd_kit_sim) == HOSTSIM_RUNNING && clubd_kit_quiet();
}

static uint32_t list_tools(void) {
    hostsim_request request = {.token = hostsim_token("caller01")};
    request.body = core_str_from_cstr(TOOLS_LIST);
    return hostsim_post(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), &request);
}

static bool answered_as_first(uint32_t client) {
    core_str_t body = hostsim_body_of(&clubd_kit_sim, client);
    return clubd_kit_status_of(client) == 200 && body.len == first_len && memcmp(body.ptr, first, first_len) == 0;
}

static uint32_t stored_rows(void) {
    uint32_t bytes = 0;
    uint32_t stored = 0;
    const mcpserve_kept *kept = hostsim_state(&clubd_kit_sim, CLUB_FRONT, "mcpserve.kept", &bytes);
    if (kept == NULL || bytes != sizeof *kept) return 0;
    for (uint32_t row = 0; row < MCPSERVE_KEPT_ROWS; row++) stored += kept->rows[row].phase == MCPSERVE_KEPT_STORED;
    return stored;
}

static bool first_answer_kept(void) {
    uint32_t client = list_tools();
    core_str_t body;
    if (client == 0 || !clubd_kit_quiet() || clubd_kit_status_of(client) != 200) return false;
    if (!clubd_kit_answer_has(client, "\"result\":")) return false;
    body = hostsim_body_of(&clubd_kit_sim, client);
    if (body.len == 0 || body.len > sizeof first) return false;
    memcpy(first, body.ptr, body.len);
    first_len = (uint32_t)body.len;
    return true;
}

static bool answers_as_first(uint32_t asks) {
    for (uint32_t ask = 0; ask < asks; ask++) {
        uint32_t client = list_tools();
        if (client == 0 || !clubd_kit_quiet() || !answered_as_first(client)) return false;
    }
    return true;
}

static bool kept_and_stopped(void) {
    if (!serving_with_room() || !kit_declared() || !first_answer_kept()) return false;
    return answers_as_first(ASKS - 1u) && stored_rows() > 0 && clubd_kit_stopped();
}

static uint32_t each_blob(bool damage) {
    ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_BLOBS);
    uint32_t count = 0;
    bool more = false;
    if (files.ops->list(files.ctx, core_str_from_cstr(""), (ports_kfs_page_t){listing, LIST_CAP, &count, &more}) != PORTS_KFS_OK) return 0;
    for (uint32_t index = 0; index < count; index++) {
        core_str_t name = {.ptr = listing[index].name, .len = listing[index].name_len};
        if (damage) (void)files.ops->replace(files.ctx, name, (ports_bytes_t){"damaged", 7}, 0600);
        if (!damage) (void)files.ops->remove(files.ctx, name);
    }
    return count;
}

static bool restarted_answers_as_before(void) {
    if (hostsim_start(&clubd_kit_sim) != HOSTSIM_RUNNING || !clubd_kit_quiet()) return false;
    return answers_as_first(ASKS) && stored_rows() > 0;
}

static void t_a_kept_answer_whose_blob_was_lost_is_rebuilt_at_start(ctest_t *test) {
    CHECK(test, kept_and_stopped());
    CHECK(test, each_blob(false) > 0);
    CHECK_EQ_U64(test, each_blob(false), 0);
    CHECK(test, restarted_answers_as_before());
    CHECK_EQ_U64(test, kit_said("blobs: rebuilt "), 1);
    CHECK_EQ_U64(test, kit_said("; 0 not found there"), 1);
    CHECK(test, clubd_kit_stopped());
}

static void t_a_kept_answer_whose_blob_was_damaged_is_rebuilt_at_start(ctest_t *test) {
    CHECK(test, kept_and_stopped());
    CHECK(test, each_blob(true) > 0);
    CHECK(test, restarted_answers_as_before());
    CHECK_EQ_U64(test, kit_said("blobs: rebuilt "), 1);
    CHECK(test, clubd_kit_stopped());
}

static void t_a_start_with_its_blobs_whole_rebuilds_nothing(ctest_t *test) {
    CHECK(test, kept_and_stopped());
    CHECK(test, restarted_answers_as_before());
    CHECK_EQ_U64(test, kit_said("blobs: rebuilt "), 0);
    CHECK(test, clubd_kit_stopped());
}

CTEST_SUITE("clubd_kept",
            {"a_kept_answer_whose_blob_was_lost_is_rebuilt_at_start",
             t_a_kept_answer_whose_blob_was_lost_is_rebuilt_at_start},
            {"a_kept_answer_whose_blob_was_damaged_is_rebuilt_at_start",
             t_a_kept_answer_whose_blob_was_damaged_is_rebuilt_at_start},
            {"a_start_with_its_blobs_whole_rebuilds_nothing", t_a_start_with_its_blobs_whole_rebuilds_nothing})
