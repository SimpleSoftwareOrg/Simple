#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/said/said.h"
#include "systems/factory_work/run/said_page/said_page.h"

enum { SAID_ROW_BYTES = 160, SAID_MILLIS_PER_TENTH = 100, SAID_TENTHS = 10 };

typedef struct said_row {
    char room[SAID_ROW_BYTES];
    core_buf_t text;
} said_row;

static void begin(said_row *row, const char *text) {
    (void)core_buf_init(&row->text, row->room, sizeof row->room);
    core_buf_put_str(&row->text, core_str_from_cstr(text));
}

static void add(said_row *row, const char *before, uint64_t number, const char *after) {
    core_buf_put_str(&row->text, core_str_from_cstr(before));
    core_buf_put_u64(&row->text, number);
    core_buf_put_str(&row->text, core_str_from_cstr(after));
}

static void say(page_rows *pen, const said_row *row) {
    page_rows_put(pen, PAGE_ROWS_OURS, core_buf_str(&row->text));
}

static void quote(page_rows *pen, core_str_t text) {
    size_t from = 0;
    while (from < text.len) {
        const char *end = memchr(text.ptr + from, '\n', text.len - from);
        size_t len = end == NULL ? text.len - from : (size_t)(end - text.ptr) - from;
        page_rows_quote(pen, PAGE_ROWS_THEIRS, (core_str_t){text.ptr + from, len});
        from += len + 1u;
    }
}

static void put_message(page_rows *pen, const said_text *said) {
    static const char *const states[] = {"The agent left no final message.", "", "The agent's last message is hidden: it contains the model key.",
                                         "The agent's last message is not known: the end of the output is missing or could not be read."};
    const said_facts *facts = &said->facts;
    said_row row;
    begin(&row, states[facts->message]);
    if (facts->message == SAID_MESSAGE) {
        add(&row, "The agent's last message, ", facts->message_bytes, facts->message_bytes == 1u ? " byte" : " bytes");
        if (facts->message_shown < facts->message_bytes) add(&row, ". Shown: the first ", facts->message_shown, "");
    }
    say(pen, &row);
    quote(pen, said->message);
}

static void put_count(page_rows *pen, const said_facts *facts) {
    said_row row;
    begin(&row, "Commands, according to the agent's output: ");
    add(&row, facts->whole == 1u ? "" : "at least ", facts->commands, "");
    if (facts->commands > 0u) add(&row, facts->whole == 1u ? ", " : ", at least ", facts->failed, " failed. Last first");
    if (facts->listed < facts->commands) add(&row, ". Shown: the last ", facts->listed, "");
    say(pen, &row);
    if (facts->whole == 1u) return;
    begin(&row, "The output is too long or cut, not read completely.");
    say(pen, &row);
}

static void say_ending(said_row *row, const said_command *command) {
    static const char *const endings[] = {"exit ", "stopped with an error", "exit not known"};
    begin(row, "According to the agent's output: ");
    core_buf_put_str(&row->text, core_str_from_cstr(endings[command->ending]));
    if (command->ending != SAID_EXITED) return;
    if (command->code < 0) add(row, "-", (uint64_t)(-(int64_t)command->code), "");
    else add(row, "", (uint64_t)command->code, "");
}

static void put_command(page_rows *pen, const said_command *command, core_str_t text) {
    uint32_t tenths = command->millis / SAID_MILLIS_PER_TENTH;
    said_row row;
    say_ending(&row, command);
    if (command->millis != UINT32_MAX) {
        add(&row, ", ", tenths / SAID_TENTHS, ".");
        add(&row, "", tenths % SAID_TENTHS, " s");
    }
    if (command->hidden == 1u) core_buf_put_str(&row.text, core_str_from_cstr(". Hidden: holds the model key"));
    if (command->shown < command->bytes) {
        add(&row, ". Shown: the first ", command->shown, "");
        add(&row, " of ", command->bytes, " bytes");
    }
    say(pen, &row);
    quote(pen, text);
}

static bool command_at(said_text said, uint32_t place, said_command *command, core_str_t *text) {
    for (uint32_t index = 0; index < place; index++) {
        if (!said_next(&said, command, text)) return false;
    }
    return said_next(&said, command, text);
}

static const char *word_of(uint8_t result) {
    if (result == REPORT_PASSED) return "passed";
    return result == REPORT_FAILED ? "failed" : "no result";
}

static void put_claim(page_rows *pen, const report_check *check) {
    core_str_t text = {check->command, check->len < REPORT_COMMAND ? check->len : REPORT_COMMAND};
    page_rows_put(pen, PAGE_ROWS_OURS, core_str_from_cstr(word_of(check->result)));
    page_rows_put(pen, PAGE_ROWS_THEIRS, text);
    if (!page_rows_telling(text)) return;
    page_rows_put(pen, PAGE_ROWS_OURS, core_str_from_cstr("^ looks like a key or a path of this machine"));
    pen->got.marked++;
}

static const char *claims_word(const report *agent, uint8_t claims) {
    if (claims == SAID_PAGE_CLAIMS_NEXT) return "The pull request will say, not verified: ";
    if (claims == SAID_PAGE_CLAIMS_PULL) return "The pull request says, not verified: ";
    return agent == NULL ? "In no pull request: " : "The agent claims, in no pull request, not verified: ";
}

static const char *missing_word(uint8_t status) {
    if (status == SAID_PAGE_READING) {
        return "The agent's output was still being read when this page was opened: its last message and its commands are not known yet. "
               "Open it again.";
    }
    if (status >= SAID_PAGE_READ) return "The agent's output was read, but the stored last message and commands cannot be read any more.";
    return "The agent's output was not read: its last message and its commands are not known.";
}

static void put_claims(page_rows *pen, const report *agent, uint8_t claims) {
    char line[REPORT_LINE];
    said_row row;
    uint32_t shown = agent == NULL ? 0u : agent->checks;
    if (shown > REPORT_CHECKS) shown = REPORT_CHECKS;
    begin(&row, claims_word(agent, claims));
    core_buf_put(&row.text, line, report_line(agent, line, sizeof line));
    say(pen, &row);
    for (uint32_t index = 0; index < shown; index++) put_claim(pen, &agent->rows[index]);
    if (agent == NULL || agent->checks == shown) return;
    begin(&row, "");
    add(&row, "and ", agent->checks - shown, " more, not named");
    say(pen, &row);
}

static void put_unnamed(page_rows *pen, uint32_t unnamed) {
    char line[REPORT_LINE];
    core_buf_t more;
    if (unnamed == 0u || !core_buf_init(&more, line, sizeof line)) return;
    core_buf_put_u64(&more, unnamed);
    core_buf_put_str(&more, core_str_from_cstr(" more, not named"));
    page_rows_put(pen, PAGE_ROWS_OURS, (core_str_t){line, core_buf_len(&more)});
}

static void put_done(page_rows *pen, const report *agent) {
    core_str_t left;
    core_str_t line;
    if (agent == NULL || agent->done_notes == 0u) return;
    page_rows_put(pen, PAGE_ROWS_OURS, core_str_from_cstr("Its answers to the Done items, in its own words:"));
    left = (core_str_t){agent->done, agent->done_bytes};
    while (core_str_split_once(left, core_str_from_cstr("\n"), &line, &left)) page_rows_put(pen, PAGE_ROWS_THEIRS, line);
    put_unnamed(pen, agent->done_all - agent->done_shown);
}

static const report *report_of(const said_page_from *from) {
    const unsigned char *bytes = (const unsigned char *)from->report.ptr;
    if (bytes == NULL || !report_read(&from->room->reader, bytes, from->report.len, &from->room->agent)) return NULL;
    return &from->room->agent;
}

static void put_said(page_rows *pen, said_text *said) {
    said_command command;
    core_str_t text;
    put_message(pen, said);
    put_count(pen, &said->facts);
    for (uint32_t left = said->facts.listed; left > 0u; left--) {
        if (command_at(*said, left - 1u, &command, &text)) put_command(pen, &command, text);
    }
}

page_got said_page_write(core_buf_t *into, const said_page_from *from, const page_ask *ask) {
    page_rows pen = {.into = into, .ask = ask};
    said_text said;
    bool some = from->said.ptr != NULL;
    const report *agent;
    if (!page_rows_ask_ok(ask) || (some && !said_open(from->said, &said))) return pen.got;
    agent = report_of(from);
    put_claims(&pen, agent, from->claims);
    put_done(&pen, agent);
    if (some) put_said(&pen, &said);
    else page_rows_put(&pen, PAGE_ROWS_OURS, core_str_from_cstr(missing_word(from->status)));
    return page_rows_end(&pen);
}
