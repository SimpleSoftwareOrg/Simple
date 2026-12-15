#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_steady/outside_steady.h"
#include "systems/outside/shared/outside_steady/tests/steadyfx.h"

enum { PAIR = 2 };

static steadyfx_text given;
static steadyfx_text expected;

static const char LOOKALIKE[] = "{\"duration\":9.5,\"meta\":{\"duration\":8.5,\"timings\":{\"sql_duration_ms\":7.5}}}";

static bool icash_settles(const char *nonce, const char *rows) {
    given.len = 0;
    expected.len = 0;
    steadyfx_icash(&given, nonce, rows);
    steadyfx_icash(&expected, "0", rows);
    return steadyfx_becomes(outside_steady_icash, &given, &expected);
}

static bool d1_settles(const char *rows, const char *sql_duration, const char *duration) {
    given.len = 0;
    expected.len = 0;
    steadyfx_d1(&given, rows, sql_duration, duration);
    steadyfx_d1(&expected, rows, "0", "0");
    return steadyfx_becomes(outside_steady_d1, &given, &expected);
}

static bool kept(steadyfx_fn settle, const char *body) {
    given.len = 0;
    steadyfx_put(&given, body);
    return steadyfx_becomes(settle, &given, &given);
}

static bool icash_kept(const char *from, const char *into) {
    given.len = 0;
    steadyfx_icash(&given, "1765800000", "");
    return steadyfx_swap(&given, from, into) && steadyfx_becomes(outside_steady_icash, &given, &given);
}

static bool d1_kept(const char *from, const char *into) {
    given.len = 0;
    steadyfx_d1(&given, steadyfx_named_row, "1.5", "2.5");
    return steadyfx_swap(&given, from, into) && steadyfx_becomes(outside_steady_d1, &given, &given);
}

static void t_only_the_envelope_nonce_becomes_0(ctest_t *test) {
    CHECK(test, icash_settles("1765800000", steadyfx_named_row));
    CHECK(test, icash_settles("1765800000", ""));
    CHECK(test, icash_settles("0", steadyfx_named_row));
    CHECK(test, icash_settles("12345678901234567890123456789012", LOOKALIKE));
}

static void t_only_the_query_times_become_0(ctest_t *test) {
    CHECK(test, d1_settles(steadyfx_named_row, "0.2431", "0.2431"));
    CHECK(test, d1_settles("", "12", "1.5e-3"));
    CHECK(test, d1_settles(steadyfx_named_row, "0", "2E+4"));
    CHECK(test, d1_settles(LOOKALIKE, "3.25", "0"));
}

static void t_another_icash_answer_is_kept(ctest_t *test) {
    CHECK(test, kept(outside_steady_icash, "{\"nonce\":\"5\",\"status\":0,\"message\":\"Bad signature or nonce\"}"));
    CHECK(test, kept(outside_steady_icash, "{\"nonce\":\"5\",\"status\":1,\"data\":{\"OperationID\":3}}"));
    CHECK(test, kept(outside_steady_icash, "{\"status\":1,\"nonce\":\"5\",\"data\":{\"TotalRecords\":3,\"Data\":[]}}"));
    CHECK(test, kept(outside_steady_icash, ""));
}

static void t_a_new_icash_shape_is_kept(ctest_t *test) {
    CHECK(test, icash_kept("\"status\":1", "\"status\":0"));
    CHECK(test, icash_kept("\"1765800000\"", "1765800000"));
    CHECK(test, icash_kept("1765800000", "17658000x0"));
    CHECK(test, icash_kept("1765800000", "123456789012345678901234567890123"));
    CHECK(test, icash_kept("{\"nonce\"", " {\"nonce\""));
    CHECK(test, icash_kept("[]}}", "[]}}\n"));
    CHECK(test, icash_kept("[]}}", "[]},\"nonce\":\"6\"}"));
}

static void t_a_d1_write_or_error_is_kept(ctest_t *test) {
    CHECK(test, d1_kept("\"changes\":0", "\"changes\":1"));
    CHECK(test, d1_kept("\"rows_written\":0", "\"rows_written\":2"));
    CHECK(test, d1_kept("\"changed_db\":false", "\"changed_db\":true"));
    CHECK(test, d1_kept("\"errors\":[]", "\"errors\":[{\"code\":7500}]"));
    CHECK(test, d1_kept("\"messages\":[]", "\"messages\":[\"slow\"]"));
    CHECK(test, kept(outside_steady_d1, "{\"result\":[],\"errors\":[{\"code\":7500}],\"messages\":[],\"success\":false}"));
    CHECK(test, kept(outside_steady_d1, ""));
}

static void t_a_new_d1_shape_is_kept(ctest_t *test) {
    CHECK(test, d1_kept("\"total_attempts\":1", "\"total_attempts\":1,\"extra\":2"));
    CHECK(test, d1_kept("\"size_after\"", "\"size_before\""));
    CHECK(test, d1_kept("v3-prod", "v3\\\"prod"));
    CHECK(test, d1_kept("\"sql_duration_ms\":1.5", "\"sql_duration_ms\":\"1.5\""));
    CHECK(test, d1_kept("\"sql_duration_ms\":1.5", "\"sql_duration_ms\":01.5"));
    CHECK(test, d1_kept("\"duration\":2.5", "\"duration\":2."));
    CHECK(test, d1_kept("\"duration\":2.5", "\"duration\":null"));
    CHECK(test, d1_kept("{\"result\"", " {\"result\""));
}

static void t_an_answer_to_two_queries_is_kept(ctest_t *test) {
    given.len = 0;
    expected.len = 0;
    steadyfx_d1(&expected, steadyfx_named_row, "1.5", "2.5");
    for (uint32_t copy = 0; copy < PAIR; copy++) {
        memcpy(given.bytes + given.len, expected.bytes, expected.len);
        given.len += expected.len;
    }
    CHECK(test, steadyfx_becomes(outside_steady_d1, &given, &given));
    CHECK(test, steadyfx_swap(&given, "}],\"errors\":[],\"messages\":[],\"success\":true}", "}]}"));
    CHECK(test, steadyfx_becomes(outside_steady_d1, &given, &given));
}

static void t_every_cut_answer_is_kept(ctest_t *test) {
    given.len = 0;
    steadyfx_d1(&given, steadyfx_named_row, "1.5", "2.5");
    while (given.len > 0) {
        given.len--;
        CHECK(test, steadyfx_becomes(outside_steady_d1, &given, &given));
    }
    steadyfx_icash(&given, "1765800000", steadyfx_named_row);
    while (given.len > 0) {
        given.len--;
        CHECK(test, steadyfx_becomes(outside_steady_icash, &given, &given));
    }
}

static void t_no_bytes_give_no_answer(ctest_t *test) {
    CHECK_EQ_U64(test, outside_steady_d1(NULL, 0), 0);
    CHECK_EQ_U64(test, outside_steady_icash(NULL, 0), 0);
}

CTEST_SUITE("outside_steady", {"only_the_envelope_nonce_becomes_0", t_only_the_envelope_nonce_becomes_0},
            {"only_the_query_times_become_0", t_only_the_query_times_become_0},
            {"another_icash_answer_is_kept", t_another_icash_answer_is_kept},
            {"a_new_icash_shape_is_kept", t_a_new_icash_shape_is_kept},
            {"a_d1_write_or_error_is_kept", t_a_d1_write_or_error_is_kept},
            {"a_new_d1_shape_is_kept", t_a_new_d1_shape_is_kept},
            {"an_answer_to_two_queries_is_kept", t_an_answer_to_two_queries_is_kept},
            {"every_cut_answer_is_kept", t_every_cut_answer_is_kept},
            {"no_bytes_give_no_answer", t_no_bytes_give_no_answer})
