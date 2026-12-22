#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

static char posting_desk_json_audit_escape_out[64];

static void posting_desk_json_audit_escape_quote_backslash_tab_newline(ctest_t *test) {
    posting_desk_json_fields fields = {.title = core_str_from_cstr("\"\\\t\n")};
    static const char expected[] = "{\"title\":\"" "\\\"\\\\\\t\\n" "\"}";
    posting_desk_json_result res;
    memset(posting_desk_json_audit_escape_out, 'Z', sizeof posting_desk_json_audit_escape_out);
    res = posting_desk_json_build(&fields, posting_desk_json_audit_escape_out,
                                  sizeof posting_desk_json_audit_escape_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.bytes, 20u);
    CHECK_EQ_U64(test, res.field_count, 1u);
    CHECK_EQ_MEM(test, posting_desk_json_audit_escape_out, res.bytes, expected, sizeof expected - 1u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_escape_out[20], 0x5Au);
}

CTEST_SUITE("posting_desk_json_audit_escape",
            {"escape_quote_backslash_tab_newline", posting_desk_json_audit_escape_quote_backslash_tab_newline})
