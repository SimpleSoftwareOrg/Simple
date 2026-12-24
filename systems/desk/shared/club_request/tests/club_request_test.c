#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/shared/club_request/club_request.h"

enum { REQ_JSON = 512, REQ_TAIL = 1200, REQ_ROOM = 2 * REQ_JSON + CLUB_REQUEST_EXTRA_BYTES };

typedef struct req_refusal {
    const char *path;
    const char *secret_name;
    uint32_t text_bytes;
    uint32_t tail_cap;
    uint32_t outcome;
} req_refusal;

static unsigned char req_room[REQ_ROOM];
static unsigned char req_tail[REQ_TAIL];
static char req_text[REQ_JSON + 1];

static void req_args(json_writer_t *writer, const void *context) {
    const core_str_t *text = context;
    const uint8_t hash[2] = {0x0fu, 0xa0u};
    club_request_put_text(writer, "action", *text);
    club_request_put_number(writer, "step", 7u);
    club_request_put_hash(writer, "hash", hash, sizeof hash);
}

static uint32_t req_build(const req_refusal *row, club_request_built *built) {
    const outcall_go event = {.service = 2u, .operation = 1u, .budget_ms = 5000u};
    const core_str_t text = {req_text, row->text_bytes};
    const club_request_call call = {
        .host = {"club.test.example", 17u}, .path = core_str_from_cstr(row->path), .secret_name = core_str_from_cstr(row->secret_name),
        .event = &event, .go_seq = 9u, .write_args = req_args, .context = &text, .json_most = REQ_JSON, .tail_most = REQ_TAIL};
    memset(req_text, 'a', sizeof req_text);
    memset(built, 0, sizeof *built);
    built->tail = req_tail;
    built->tail_cap = row->tail_cap;
    return club_request_build(&call, req_room, built);
}

static bool req_tail_has(const club_request_built *built, const char *text) {
    const size_t len = strlen(text);
    for (size_t start = 0u; start + len <= built->tail_bytes; start++) {
        if (memcmp(built->tail + start, text, len) == 0) return true;
    }
    return false;
}

static void t_the_callers_words_stand_in_the_arguments(ctest_t *test) {
    const req_refusal plain = {"", "", 3u, REQ_TAIL, OUTCALL_OUTCOME_OK};
    club_request_built built;
    CHECK_EQ_U64(test, req_build(&plain, &built), OUTCALL_OUTCOME_OK);
    CHECK(test, req_tail_has(&built, "\"id\":1,"));
    CHECK(test, req_tail_has(&built, "\"arguments\":{\"action\":\"aaa\",\"step\":7,\"hash\":\"0fa0\"}"));
    CHECK(test, req_tail_has(&built, "/mcp"));
    CHECK(test, req_tail_has(&built, "DESK_CLUB_TOKEN"));
    CHECK_EQ_U64(test, built.fixed.go_seq, 9u);
    CHECK_EQ_U64(test, built.fixed.to_blob, 0u);
}

static void t_a_request_that_does_not_fit_is_none(ctest_t *test) {
    static const req_refusal rows[] = {
        {"mcp", "", 3u, REQ_TAIL, OUTCALL_OUTCOME_NOT_CONFIGURED},
        {"/a b", "", 3u, REQ_TAIL, OUTCALL_OUTCOME_NOT_CONFIGURED},
        {"/a\n", "", 3u, REQ_TAIL, OUTCALL_OUTCOME_NOT_CONFIGURED},
        {"/mcp", "A NAME", 3u, REQ_TAIL, OUTCALL_OUTCOME_NOT_CONFIGURED},
        {"/mcp", "A}", 3u, REQ_TAIL, OUTCALL_OUTCOME_NOT_CONFIGURED},
        {"/mcp", "", REQ_JSON, REQ_TAIL, OUTCALL_OUTCOME_REFUSED},
        {"/mcp", "", 3u, 100u, OUTCALL_OUTCOME_REFUSED},
    };
    for (size_t index = 0u; index < sizeof rows / sizeof rows[0]; index++) {
        club_request_built built;
        CHECK_EQ_U64(test, req_build(&rows[index], &built), rows[index].outcome);
        CHECK_EQ_U64(test, built.tail_bytes, 0u);
        CHECK_EQ_U64(test, built.fixed.host_bytes, 0u);
    }
}

static void t_names_and_paths_have_an_end(ctest_t *test) {
    static char long_text[CLUB_REQUEST_PATH_MOST + 1];
    memset(long_text, 'a', sizeof long_text);
    long_text[0] = '/';
    CHECK(test, club_request_path_ok((core_str_t){long_text, CLUB_REQUEST_PATH_MOST}));
    CHECK(test, !club_request_path_ok((core_str_t){long_text, CLUB_REQUEST_PATH_MOST + 1}));
    CHECK(test, club_request_secret_name_ok((core_str_t){long_text + 1, CLUB_REQUEST_SECRET_MOST}));
    long_text[0] = 'a';
    CHECK(test, !club_request_secret_name_ok((core_str_t){long_text, CLUB_REQUEST_SECRET_MOST + 1}));
    CHECK(test, !club_request_secret_name_ok((core_str_t){0}));
    CHECK(test, !club_request_path_ok((core_str_t){0}));
}

CTEST_SUITE("club_request", {"the_callers_words_stand_in_the_arguments", t_the_callers_words_stand_in_the_arguments},
            {"a_request_that_does_not_fit_is_none", t_a_request_that_does_not_fit_is_none},
            {"names_and_paths_have_an_end", t_names_and_paths_have_an_end})
