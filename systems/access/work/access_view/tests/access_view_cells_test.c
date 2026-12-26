#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/access/work/access_view/tests/access_view_bench.h"

static char g_cells[4096];
static char g_words[256];

static core_str_t cells_plain(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool cells_write(core_buf_t *buffer, uint16_t tool) {
    rows_words words = {.place = g_words, .capacity = sizeof g_words, .shown = cells_plain, .broken = core_str_from_cstr("(broken)")};
    uint32_t bytes = 0;
    const unsigned char *tail = access_view_bench_tail(&bytes);
    rows_data data;
    rows_place place = {0};
    json_writer_t writer;
    if (tail == NULL || !rows_data_open(&data, tail, bytes, access_view_table_of(tool))) return false;
    if (!core_buf_init(buffer, g_cells, sizeof g_cells) || !json_w_init(&writer, buffer)) return false;
    json_w_begin_array(&writer);
    while (rows_data_next(&data, &place)) {
        if (!rows_data_write(&data, place, &words, &writer)) return false;
    }
    json_w_end_array(&writer);
    return json_w_done(&writer);
}

static bool cells_are(uint16_t tool, uint32_t person, const char *expected) {
    core_buf_t buffer;
    access_view_bench_ask_data(tool, person, CALL_CALLER_PERSON, 0);
    if (!cells_write(&buffer, tool)) return false;
    for (size_t index = 0; index < core_buf_len(&buffer); index++) {
        if (g_cells[index] == '"') g_cells[index] = '\'';
    }
    return core_str_eq(core_buf_str(&buffer), core_str_from_cstr(expected));
}

static void t_the_cells_of_people_and_teams(ctest_t *test) {
    access_view_bench_load_fixture();
    CHECK(test, cells_are(ACCESS_TOOL_PEOPLE_LIST, 1,
        "[{'id':1,'role':'owner','teams':[]},"
        "{'id':2,'role':'member','teams':[{'project':70,'since':1798020000,'by':1}]},"
        "{'id':3,'role':'member','teams':[]},"
        "{'id':4,'role':'member','teams':[]},"
        "{'id':5,'role':'member','teams':[{'project':70,'since':1798020000,'by':3},{'project':80,'since':1798020000}]},"
        "{'id':70,'role':'member','teams':[]}]"));
    CHECK(test, cells_are(ACCESS_TOOL_TEAMS_LIST, 1,
        "[{'id':70,'people':[{'person':2,'since':1798020000,'by':1},{'person':5,'since':1798020000,'by':3}]},"
        "{'id':80,'people':[{'person':5,'since':1798020000}]}]"));
    CHECK(test, cells_are(ACCESS_TOOL_INVITATIONS_LIST, 1, "[{'id':4,'by':1,'until':1798624800}]"));
}

static void t_the_cells_of_passkeys_and_sessions(ctest_t *test) {
    access_view_bench_load_fixture();
    access_view_bench_fill_sessions(3, 100);
    access_view_bench_get_world()->sessions.rows[1].kind = PASSKEYS_WINDOW;
    access_view_bench_get_world()->sessions.rows[2].kind = 3;
    CHECK(test, cells_are(ACCESS_TOOL_PASSKEYS_LIST, 5, "[{'id':50,'used':1798020000},{'id':51}]"));
    CHECK(test, cells_are(ACCESS_TOOL_SESSIONS_LIST, 1,
        "[{'id':100,'kind':'browser','passkey':10,'until':1798624800},"
        "{'id':101,'kind':'window','passkey':10,'until':1798624800},"
        "{'id':102,'kind':'program','passkey':10,'until':1798624800}]"));
}

static void t_the_cells_of_acts(ctest_t *test) {
    static const char odd_act[] =
        "[{'id':500,'kind':'kind 13','class':'machine','by':12,'until':1798192800,"
        "'text':'Up to 20 euros in December.','page':'/door/act/500'}]";
    access_view_bench_load_fixture();
    CHECK(test, cells_are(ACCESS_TOOL_ACTS_LIST, 1,
        "[{'id':500,'kind':'money limit','class':'person','by':2,'until':1798192800,"
        "'text':'Up to 20 euros in December.','page':'/door/act/500'},"
        "{'id':502,'kind':'new version','class':'agent','by':5,'until':1798192800,"
        "'text':'Version 7 of project 70 for everybody.','page':'/door/act/502'},"
        "{'id':503,'kind':'machine out','class':'person','by':1,'until':1798192800,"
        "'text':'Opener 4, machine 14, is taken out because it is gone.','page':'/door/act/503','agreed':1}]"));
    access_view_bench_get_world()->waiting.count = 1;
    access_view_bench_get_world()->waiting.rows[0].kind = 13;
    access_view_bench_get_world()->waiting.rows[0].asker = 12;
    access_view_bench_get_world()->waiting.rows[0].asker_class = ACTS_ASKER_MACHINE;
    CHECK(test, cells_are(ACCESS_TOOL_ACTS_LIST, 1, odd_act));
}

static void t_the_cells_of_keys_and_openers(ctest_t *test) {
    access_view_bench_load_fixture();
    access_view_bench_get_world()->book.rows[0].copies = 0;
    CHECK(test, cells_are(ACCESS_TOOL_KEYS_LIST, 1,
        "[{'id':3,'name':'MAIL_KEY','version':2,'mark':'fingerprint 01020304','state':'only on one machine yet',"
        "'changed':1798020000,'by':1,'places':[{'place':2,'used':1798106400}]},"
        "{'id':4,'name':'BANK_LOGIN','version':0,'mark':'no value','state':'replace it at its source',"
        "'changed':1798020000,'by':0,'places':[]},"
        "{'id':5,'name':'name sealed','version':1,'mark':'fingerprint abababab','changed':1798020000,'by':1,'places':[]}]"));
    CHECK(test, cells_are(ACCESS_TOOL_OPENERS_LIST, 1,
        "[{'id':1,'kind':'machine','machine':12,'added':1798020000,'by':1},"
        "{'id':2,'kind':'paper','added':1798020000,'by':1}]"));
}

CTEST_SUITE("access_view_cells",
            {"the_cells_of_people_and_teams", t_the_cells_of_people_and_teams},
            {"the_cells_of_passkeys_and_sessions", t_the_cells_of_passkeys_and_sessions},
            {"the_cells_of_acts", t_the_cells_of_acts},
            {"the_cells_of_keys_and_openers", t_the_cells_of_keys_and_openers})
