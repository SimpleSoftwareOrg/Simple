#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/view/declare/declare.h"

enum { CLIENT_KEEPS = 2048, ARENA_BYTES = 8388608 };

static const char TOOLS_LIST[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}";
static const char OWN_TEXT_LATER[] = "posting";
static unsigned char arena_bytes[ARENA_BYTES];
static _Alignas(16) unsigned char blob_store[CLUB_DISK_STORE_BYTES];

static bool serving(void) {
    hostsim_config given = {.root = &clubd_root_config};
    uint64_t room = club_disk_bytes(&clubd_root_config);
    size_t storage = simfs_storage_bytes(HOSTSIM_BLOB_FILES, (size_t)room);
    if (room == 0 || storage == 0 || storage > sizeof blob_store) return false;
    given.blobs = (hostsim_place){.storage = blob_store, .storage_bytes = storage, .data_bytes = (size_t)room};
    if (!club_disk_ready(&given) || !hostsim_init(&clubd_kit_sim, &given)) return false;
    if (hostsim_serve_keys(&clubd_kit_sim) != 1) return false;
    return hostsim_start(&clubd_kit_sim) == HOSTSIM_RUNNING && clubd_kit_quiet() && kit_declared();
}

static const json_value_t *member(const json_value_t *object, const char *key) {
    return json_obj_get(object, core_str_from_cstr(key));
}

static core_str_t list_answer(void) {
    static const core_str_t none = {NULL, 0};
    hostsim_request request = {.token = hostsim_token("caller01")};
    uint32_t client;
    request.body = core_str_from_cstr(TOOLS_LIST);
    client = hostsim_post(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), &request);
    if (client == 0 || !clubd_kit_quiet() || clubd_kit_status_of(client) != 200) return none;
    return hostsim_body_of(&clubd_kit_sim, client);
}

static const json_value_t *listed_tools(core_arena_t *arena) {
    const json_value_t *root = NULL;
    core_str_t answer = list_answer();
    if (answer.len == 0 || json_parse(arena, answer, NULL, (json_output_t){&root, NULL}) != JSON_OK) return NULL;
    return member(member(root, "result"), "tools");
}

static bool in_a_name(char byte) {
    return (byte >= 'a' && byte <= 'z') || byte == '_';
}

static bool says(core_str_t text, core_str_t word) {
    size_t end = text.len < CLIENT_KEEPS ? text.len : CLIENT_KEEPS;
    for (size_t start = 0; start + word.len <= end; start++) {
        if (memcmp(text.ptr + start, word.ptr, word.len) != 0) continue;
        if (start > 0 && in_a_name(text.ptr[start - 1])) continue;
        if (start + word.len < text.len && in_a_name(text.ptr[start + word.len])) continue;
        return true;
    }
    return false;
}

static uint32_t names_cut_off(const json_value_t *tool, core_str_t text) {
    const json_value_t *action = member(member(member(tool, "inputSchema"), "properties"), "action");
    const json_value_t *names = member(action, "enum");
    uint32_t cut = 0;
    for (size_t index = 0; index < json_len(names); index++) {
        core_str_t name = {NULL, 0};
        if (json_get_str(json_at(names, index), &name) && !says(text, name)) {
            printf("cut off: %.*s\n", (int)name.len, name.ptr);
            cut++;
        }
    }
    return json_len(names) == 0 ? 1u : cut;
}

static bool cut_family(const json_value_t *tool, core_str_t *text) {
    core_str_t family = {NULL, 0};
    if (!json_get_str(member(tool, "name"), &family) || !json_get_str(member(tool, "description"), text)) return false;
    return text->len > CLIENT_KEEPS && !core_str_eq(family, core_str_from_cstr(OWN_TEXT_LATER));
}

static void t_a_long_family_description_names_every_action_before_the_cut(ctest_t *test) {
    core_arena_t arena;
    const json_value_t *tools;
    uint32_t over = 0;
    CHECK(test, serving() && core_arena_init(&arena, arena_bytes, sizeof arena_bytes));
    tools = listed_tools(&arena);
    CHECK(test, json_len(tools) > 0);
    for (size_t index = 0; index < json_len(tools); index++) {
        core_str_t text = {NULL, 0};
        if (!cut_family(json_at(tools, index), &text)) continue;
        CHECK_EQ_U64(test, names_cut_off(json_at(tools, index), text), 0);
        over++;
    }
    CHECK(test, over > 0);
    CHECK(test, clubd_kit_stopped());
}

static void t_a_full_tool_list_still_fits_the_answer(ctest_t *test) {
    uint64_t declared = declare_tables_list_bytes(club_tables, CLUB_TABLES);
    uint64_t answered;
    CHECK(test, serving());
    answered = list_answer().len;
    CHECK(test, declared > 0 && answered > 0);
    CHECK(test, answered * ENDPOINTS_LIST_MAX < declared * MCPSERVE_BODY_BYTES);
    CHECK(test, clubd_kit_stopped());
}

CTEST_SUITE("clubd_descriptions",
            {"a_full_tool_list_still_fits_the_answer", t_a_full_tool_list_still_fits_the_answer},
            {"a_long_family_description_names_every_action_before_the_cut",
             t_a_long_family_description_names_every_action_before_the_cut})
