#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/factory/scan/scan_login.h"
#include "apps/factory/scan/scan_report.h"
#include "ctest/ctest.h"

enum { TEST_BIG_STR = 5000, TEST_JSON_CAP = 12000 };

static scan_login_room unit_room;
static scan_tokens unit_tokens;
static scan_room unit_report;
static char unit_json[TEST_JSON_CAP];

static bool unit_take(const char *text) {
    return scan_login_take((const unsigned char *)text, strlen(text), &unit_room, &unit_tokens);
}

static bool unit_holds(const char *text) {
    return scan_tokens_hold(&unit_tokens, (const unsigned char *)text, strlen(text));
}

static void t_login_dedup_and_refresh_order(ctest_t *test) {
    static const char same[] = "{\"access_token\":\"same-tok-01234567\",\"refresh_token\":\"same-tok-01234567\"}";
    static const char eight_plus_dup[] =
        "{\"refresh_token\":\"tok0000000000001\",\"access_token\":\"tok0000000000001\","
        "\"a\":{\"access_token\":\"tok0000000000002\"},\"b\":{\"access_token\":\"tok0000000000003\"},"
        "\"c\":{\"access_token\":\"tok0000000000004\"},\"d\":{\"access_token\":\"tok0000000000005\"},"
        "\"e\":{\"access_token\":\"tok0000000000006\"},\"f\":{\"access_token\":\"tok0000000000007\"},"
        "\"g\":{\"access_token\":\"tok0000000000008\"}}";
    static const char nine[] =
        "{\"refresh_token\":\"tok0000000000001\",\"a\":{\"access_token\":\"tok0000000000002\"},"
        "\"b\":{\"access_token\":\"tok0000000000003\"},\"c\":{\"access_token\":\"tok0000000000004\"},"
        "\"d\":{\"access_token\":\"tok0000000000005\"},\"e\":{\"access_token\":\"tok0000000000006\"},"
        "\"f\":{\"access_token\":\"tok0000000000007\"},\"g\":{\"access_token\":\"tok0000000000008\"},"
        "\"h\":{\"access_token\":\"tok0000000000009\"}}";
    CHECK(test, unit_take(same) && unit_tokens.count == 1u && unit_tokens.has_refresh);
    CHECK(test, unit_take(eight_plus_dup) && unit_tokens.count == 8u && unit_tokens.has_refresh);
    CHECK(test, !unit_take(nine) && unit_tokens.count == 0u && !unit_tokens.has_refresh);
}

static void t_login_escapes_and_non_string_members(ctest_t *test) {
    CHECK(test, unit_take("{\"\\u0072efresh_token\":\"tok\\u002d0123456789ab\"}"));
    CHECK(test, unit_holds("tok-0123456789ab"));
    CHECK(test, !unit_take("{\"refresh_token\":\"tok\\u00200123456789ab\"}"));
    CHECK(test, !unit_take("{\"refresh_token\":1234567890123456}"));
    CHECK(test, !unit_take("{\"refresh_token\":null}"));
    CHECK(test, !unit_take("{\"refresh_token\":[\"0123456789abcdef\"]}"));
}

static void t_login_overlong_other_and_token_strings(ctest_t *test) {
    size_t head = strlen("{\"other\":\"");
    memcpy(unit_json, "{\"other\":\"", head);
    memset(unit_json + head, 'x', TEST_BIG_STR);
    strcpy(unit_json + head + TEST_BIG_STR, "\",\"refresh_token\":\"0123456789abcdef\"}");
    CHECK(test, unit_take(unit_json) && unit_tokens.count == 1u);
    head = strlen("{\"refresh_token\":\"");
    memcpy(unit_json, "{\"refresh_token\":\"", head);
    memset(unit_json + head, 'r', SCAN_TOKEN_MAX);
    strcpy(unit_json + head + SCAN_TOKEN_MAX, "\"}");
    CHECK(test, unit_take(unit_json) && unit_tokens.items[0].len == SCAN_TOKEN_MAX);
    memcpy(unit_json, "{\"refresh_token\":\"", head);
    memset(unit_json + head, 'r', SCAN_TOKEN_MAX + 1u);
    strcpy(unit_json + head + SCAN_TOKEN_MAX + 1u, "\"}");
    CHECK(test, !unit_take(unit_json));
}

static void t_login_id_token_dot_cases(ctest_t *test) {
    CHECK(test, unit_take("{\"refresh_token\":\"0123456789abcdef\",\"id_token\":\"no-dot-id-token-012345\"}"));
    CHECK(test, unit_holds("no-dot-id-token-012345"));
    CHECK(test, !unit_take("{\"refresh_token\":\"0123456789abcdef\",\"id_token\":\"0123456789abcdef.\"}"));
    CHECK(test, unit_take("{\"refresh_token\":\"0123456789abcdef\",\"id_token\":\"head0123456789ab.tail-0123456789ab\"}"));
    CHECK(test, !unit_holds("head0123456789ab"));
    CHECK(test, unit_holds("tail-0123456789ab"));
}

static void t_login_renewed_overlaps_and_joined_report(ctest_t *test) {
    static const char joined_ya[] = "{\"a\":\"ya29.AbCdEf\",\"b\":\"GhIjKlMnOp\"}";
    static const char joined_rf[] = "{\"a\":\"1//0AbCdEfGh\",\"b\":\"IjKlMnOpQrStUvWx\"}";
    static const char bad_dot[] = "1//0AbCdEfGhIjKlMnOpQrStU.x";
    CHECK(test, unit_take("{\"refresh_token\":\"0123456789abcdef\"}"));
    CHECK(test, unit_holds("1//0abc1//0AbCdEfGhIjKlMnOpQrStUvWx"));
    CHECK(test, unit_holds("11//0AbCdEfGhIjKlMnOpQrStUvWx"));
    CHECK(test, unit_holds("ya29.ya29.AbCdEfGhIjKlMnOp"));
    CHECK(test, unit_holds("ya29.AbCdEf\n-GhIjKlMnOp"));
    CHECK(test, !unit_holds(bad_dot));
    CHECK_EQ_U64(test, scan_report_tokens(&unit_tokens, &unit_report, (const unsigned char *)joined_ya, strlen(joined_ya)), SCAN_FOUND);
    CHECK_EQ_U64(test, scan_report_tokens(&unit_tokens, &unit_report, (const unsigned char *)joined_rf, strlen(joined_rf)), SCAN_FOUND);
}

static void t_login_null_and_empty_inputs(ctest_t *test) {
    CHECK(test, !scan_login_take(NULL, 10u, &unit_room, &unit_tokens));
    CHECK(test, !scan_login_take((const unsigned char *)"{}", 2u, NULL, &unit_tokens));
    CHECK(test, !scan_login_take((const unsigned char *)"{}", 2u, &unit_room, NULL));
    CHECK(test, !scan_login_take((const unsigned char *)"", 0u, &unit_room, &unit_tokens));
    CHECK(test, !scan_tokens_hold(NULL, (const unsigned char *)"x", 1u));
    CHECK(test, !scan_tokens_hold(&unit_tokens, NULL, 1u));
}

CTEST_SUITE("scan_login", {"login_dedup_and_refresh_order", t_login_dedup_and_refresh_order},
            {"login_escapes_and_non_string_members", t_login_escapes_and_non_string_members},
            {"login_overlong_other_and_token_strings", t_login_overlong_other_and_token_strings},
            {"login_id_token_dot_cases", t_login_id_token_dot_cases},
            {"login_renewed_overlaps_and_joined_report", t_login_renewed_overlaps_and_joined_report},
            {"login_null_and_empty_inputs", t_login_null_and_empty_inputs})
