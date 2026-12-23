#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_request/posting_request.h"

static _Alignas(16) unsigned char request_read_memory[65536];
static char request_read_text[256];
static core_arena_t request_read_arena;
static core_buf_t request_read_words;
static args_reader request_read_reader;

static args_reader *request_read_open(ctest_t *test, const char *arguments) {
    CHECK(test, core_arena_init(&request_read_arena, request_read_memory, sizeof request_read_memory));
    CHECK(test, core_buf_init(&request_read_words, request_read_text, sizeof request_read_text));
    CHECK(test, args_open(&request_read_reader, &request_read_arena, core_str_from_cstr(arguments), &request_read_words));
    return &request_read_reader;
}

static void t_request_read_a_page_has_its_limits(ctest_t *test) {
    static const char *const BAD[] = {"{\"offset\":6145}", "{\"limit\":0}", "{\"limit\":17}", "{\"offset\":-1}",
                                      "{\"offset\":\"1\"}", "{\"limit\":4294967297}", "{\"page\":1}"};
    posting_request_page page = {0};
    CHECK(test, posting_request_read_page(request_read_open(test, "{}"), &page));
    CHECK_EQ_U64(test, page.offset, 0);
    CHECK_EQ_U64(test, page.limit, 16);
    CHECK(test, posting_request_read_page(request_read_open(test, "{\"offset\":6144,\"limit\":1}"), &page));
    CHECK_EQ_U64(test, page.offset, 6144);
    CHECK_EQ_U64(test, page.limit, 1);
    for (size_t index = 0; index < sizeof BAD / sizeof BAD[0]; index++) {
        CHECK(test, !posting_request_read_page(request_read_open(test, BAD[index]), &page));
    }
}

static void t_request_read_an_id_is_the_only_argument(ctest_t *test) {
    static const char POST[] = "{\"post_id\":\"000102030405060708090a0b0c0d0e0f\"}";
    static const char EVENT[] = "{\"event_id\":\"000102030405060708090a0b0c0d0e0f\"}";
    uint8_t found[EDITORIAL_ID_BYTES] = {0};
    CHECK(test, posting_request_read_post(request_read_open(test, POST), found));
    CHECK_EQ_U64(test, found[15], 15);
    CHECK(test, posting_request_read_event(request_read_open(test, EVENT), found));
    CHECK(test, !posting_request_read_post(request_read_open(test, EVENT), found));
    CHECK(test, !posting_request_read_event(request_read_open(test, POST), found));
    CHECK(test, !posting_request_read_post(request_read_open(test, "{}"), found));
    CHECK(test, !posting_request_read_post(request_read_open(test, "{\"post_id\":\"0001\"}"), found));
    CHECK(test, posting_request_read_nothing(request_read_open(test, "{}")));
    CHECK(test, !posting_request_read_nothing(request_read_open(test, POST)));
}

static void t_request_read_clear_takes_one_name_of_each(ctest_t *test) {
    static const char *const BAD[] = {"{}", "{\"site_id\":7}", "{\"reason\":2}", "{\"site_id\":7,\"site\":7,\"reason\":2}",
                                      "{\"site\":7,\"reason\":2,\"stop_reason\":2}", "{\"site\":0,\"reason\":2}",
                                      "{\"site\":65536,\"reason\":2}", "{\"site\":7,\"reason\":12}", "{\"site\":7,\"reason\":0}"};
    posting_request_clear clear = {0};
    CHECK(test, posting_request_read_clear(request_read_open(test, "{\"site_id\":65535,\"stop_reason\":11}"), &clear));
    CHECK_EQ_U64(test, clear.site_id, 65535);
    CHECK_EQ_U64(test, clear.reason, 11);
    CHECK(test, posting_request_read_clear(request_read_open(test, "{\"site\":1,\"reason\":1}"), &clear));
    CHECK_EQ_U64(test, clear.site_id, 1);
    for (size_t index = 0; index < sizeof BAD / sizeof BAD[0]; index++) {
        CHECK(test, !posting_request_read_clear(request_read_open(test, BAD[index]), &clear));
    }
}

static void t_request_read_a_time_has_four_forms(ctest_t *test) {
    static const char HEAD[] = "{\"post_id\":\"000102030405060708090a0b0c0d0e0f\"";
    static const char *const MORE[] = {"}", ",\"at\":\"now\"}", ",\"at\":\"2030-05-06 20:00\"}", ",\"due_utc\":-5}"};
    static const uint8_t FORMS[] = {POSTING_WHEN_FORM_RHYTHM, POSTING_WHEN_FORM_NOW, POSTING_WHEN_FORM_LOCAL, POSTING_WHEN_FORM_UTC};
    char text[160];
    posting_request_time wish;
    for (size_t index = 0; index < 4u; index++) {
        (void)snprintf(text, sizeof text, "%s%s", HEAD, MORE[index]);
        CHECK_EQ_U64(test, posting_request_read_time(request_read_open(test, text), &wish), POSTING_REQUEST_TIME_OK);
        CHECK_EQ_U64(test, wish.form, FORMS[index]);
        CHECK_EQ_U64(test, wish.post_id[15], 15);
    }
    CHECK_EQ_I64(test, wish.due_utc, -5);
    (void)snprintf(text, sizeof text, "%s,\"at\":\"now\",\"due_utc\":5}", HEAD);
    CHECK_EQ_U64(test, posting_request_read_time(request_read_open(test, text), &wish), POSTING_REQUEST_TIME_BOTH);
    (void)snprintf(text, sizeof text, "%s,\"at\":7}", HEAD);
    CHECK_EQ_U64(test, posting_request_read_time(request_read_open(test, text), &wish), POSTING_REQUEST_TIME_BAD);
    CHECK_EQ_U64(test, posting_request_read_time(request_read_open(test, "{\"at\":\"now\"}"), &wish), POSTING_REQUEST_TIME_BAD);
}

CTEST_SUITE("posting_request_read",
            {"a_page_has_its_limits", t_request_read_a_page_has_its_limits},
            {"an_id_is_the_only_argument", t_request_read_an_id_is_the_only_argument},
            {"clear_takes_one_name_of_each", t_request_read_clear_takes_one_name_of_each},
            {"a_time_has_four_forms", t_request_read_a_time_has_four_forms})
