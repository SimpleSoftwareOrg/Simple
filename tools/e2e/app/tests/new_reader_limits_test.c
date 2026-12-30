#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_table.h"
#include "tools/e2e/app/tests/newkit.h"

enum { READER_CASE_BYTES = 65536, RECORDS_MOST = 64 };

static const char case_start[] = "at 1796889600\n";
static const char refusal[] = "1 Refused: this service token may not use this action. Nothing changed.";
static const char cases_refusal[] =
    "1 Refused: case files are for owners and the people they grant, signed in as a person; nothing was shown or changed.\\n";
static const char other_refusal[] = "1 Refused: this service token is not allowed here.";
static const char day_of_the_reader[] =
    "case reader-day\n"
    "at 1796889600\n"
    "initialize token:service_reader\n"
    "call token:service_reader invoices.submit_file {\"drive_file_id\":\"file-one\",\"path\":\"one.pdf\","
    "\"md5\":\"00112233445566778899aabbccddeeff\",\"size_bytes\":1000,\"mime_type\":\"application/pdf\"}\n"
    "call token:service_reader invoices.submit_file {\"drive_file_id\":\"file-one\",\"path\":\"one.pdf\","
    "\"md5\":\"00112233445566778899aabbccddeeff\",\"size_bytes\":1000,\"mime_type\":\"application/pdf\"}\n"
    "call token:service_reader invoices.list_files {\"include_unreadable\":true}\n"
    "call token:service_reader invoices.submit_reading {\"invoice_id\":1,\"outcome\":\"read\",\"extractors\":\"local\","
    "\"invoice_number\":\"A-1\",\"issue_date\":\"2026-12-01\",\"gross\":12,\"currency\":\"EUR\"}\n"
    "call token:service_reader invoices.submit_reading {\"invoice_id\":7}\n"
    "initialize token:caller01\n";
static const char closed_door[] =
    "case closed-door\n"
    "at 1796889600\n"
    "tools/list token:service_reader\n"
    "tools/list token:service_other\n"
    "initialize token:service_other\n"
    "call token:service_reader invoices.no_such_action {}\n"
    "call token:service_reader no_such_family.list {}\n"
    "call token:service_reader submit_invoice_files {}\n"
    "call token:service_reader invoices.submit_file []\n"
    "tools/list token:caller01\n"
    "tools/list -\n";

static char reader_case[READER_CASE_BYTES];
static char line_text[256];

static void put(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

static bool listed_in(const char *tool, const char *const *tools, uint8_t count) {
    for (uint8_t index = 0; index < count; index++) {
        if (strcmp(tools[index], tool) == 0) return true;
    }
    return false;
}

static bool every_action_as(const char *token, const char *arguments) {
    core_buf_t text;
    if (!core_buf_init(&text, reader_case, sizeof reader_case)) return false;
    put(&text, "case every-action\n");
    put(&text, case_start);
    for (uint16_t row = 0; row < front_table.action_count; row++) {
        put(&text, "call token:");
        put(&text, token);
        put(&text, " ");
        put(&text, front_table.actions[row].family);
        put(&text, ".");
        put(&text, front_table.actions[row].name);
        put(&text, arguments);
    }
    return !core_buf_overflow(&text);
}

static uint32_t calls_sent(void) {
    static newkit_record records[RECORDS_MOST];
    size_t count = 0;
    for (uint16_t system = 0; system < CALL_SYSTEM_MAX; system++) {
        count += newkit_records(NEWKIT_FRONT, (uint16_t)(MCP_CALL_REQUEST_1 + system), records, RECORDS_MOST);
    }
    return (uint32_t)count;
}

static const char *line_of(uint32_t step, const char *text) {
    core_buf_t line;
    if (!core_buf_init(&line, line_text, sizeof line_text)) return "";
    core_buf_put_u64(&line, step);
    put(&line, " ");
    put(&line, text);
    return core_buf_overflow(&line) ? "" : line_text;
}

static bool refused_with_a_sentence(uint32_t step, const char *text) {
    return strcmp(newkit_line(step), line_of(step, text)) == 0;
}

static void t_the_reader_does_its_daily_work(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(day_of_the_reader), E2E_OK);
    CHECK(test, newkit_line_holds(1, "serverInfo"));
    CHECK(test, newkit_line_starts(2, "2 0 Added invoice 1:"));
    CHECK(test, newkit_line_starts(3, "3 0 Already known: invoice 1 "));
    CHECK(test, newkit_line_holds(4, "invoice 1 | found "));
    CHECK(test, newkit_line_starts(5, "5 0 Recorded the reading"));
    CHECK(test, !refused_with_a_sentence(6, refusal));
    CHECK_EQ_U64(test, calls_sent(), 5);
}

typedef struct action_counts {
    uint32_t allowed;
    uint32_t audited;
    uint32_t refused;
    uint32_t cases_refused;
} action_counts;

static void check_action_row(ctest_t *test, uint16_t row, action_counts *counts) {
    const char *tool = front_table.actions[row].tool;
    bool allowed = listed_in(tool, front_server.service_tools, front_server.service_tool_count);
    bool audited = listed_in(tool, front_server.audited_refusal_tools, front_server.audited_refusal_tool_count);
    bool closed = refused_with_a_sentence(row + 1u, refusal);
    bool cases_closed = refused_with_a_sentence(row + 1u, cases_refusal);
    counts->allowed += allowed;
    counts->audited += audited;
    counts->refused += closed;
    counts->cases_refused += cases_closed;
    if (allowed && audited) CHECK_EQ_STR(test, tool, "");
    if (audited) CHECK_EQ_STR(test, newkit_line(row + 1u), line_of(row + 1u, cases_refusal));
    if ((!allowed && !audited) != closed || audited != cases_closed) CHECK_EQ_STR(test, tool, "");
}

static void t_every_other_action_of_the_server_is_refused(ctest_t *test) {
    action_counts counts = {0};
    CHECK(test, every_action_as("service_reader", " {}\n"));
    CHECK_EQ_I64(test, newkit_run(reader_case), E2E_OK);
    for (uint16_t row = 0; row < front_table.action_count; row++) check_action_row(test, row, &counts);
    CHECK_EQ_U64(test, counts.allowed, front_server.service_tool_count);
    CHECK_EQ_U64(test, counts.audited, front_server.audited_refusal_tool_count);
    CHECK_EQ_U64(test, counts.cases_refused, counts.audited);
    CHECK_EQ_U64(test, counts.refused, front_table.action_count - counts.allowed - counts.audited);
    CHECK_EQ_U64(test, calls_sent(), counts.allowed + counts.audited);
}

static void t_another_service_token_may_use_no_action(ctest_t *test) {
    uint32_t refused = 0;
    CHECK(test, every_action_as("service_other", " {}\n"));
    CHECK_EQ_I64(test, newkit_run(reader_case), E2E_OK);
    for (uint16_t row = 0; row < front_table.action_count; row++) {
        if (refused_with_a_sentence(row + 1u, other_refusal)) refused++;
    }
    CHECK_EQ_U64(test, refused, front_table.action_count);
    CHECK_EQ_U64(test, calls_sent(), 0);
}

static void t_the_door_itself_answers_a_service_token_nothing_else(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run(closed_door), E2E_OK);
    for (uint32_t step = 1; step <= 7u; step++) CHECK_EQ_STR(test, newkit_line(step), line_of(step, "1 http 403"));
    CHECK(test, newkit_line_starts(8, "8 0 "));
    CHECK(test, newkit_line_holds(8, "\"tools\""));
    CHECK(test, newkit_line_holds(9, "\"tools\""));
    CHECK_EQ_U64(test, calls_sent(), 0);
}

CTEST_SUITE("new_reader_limits", {"the_reader_does_its_daily_work", t_the_reader_does_its_daily_work},
            {"every_other_action_of_the_server_is_refused", t_every_other_action_of_the_server_is_refused},
            {"another_service_token_may_use_no_action", t_another_service_token_may_use_no_action},
            {"the_door_itself_answers_a_service_token_nothing_else", t_the_door_itself_answers_a_service_token_nothing_else})
