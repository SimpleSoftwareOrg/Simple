#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "systems/factory_work/task/task_ask/src/task_ask_glue.h"

enum { TASK_ASK_DIGITS = 8, TASK_ASK_TEN = 10 };

static const char TASK_ASK_REPO[] = "SimpleSoftwareOrg/jui";
static const char TASK_ASK_BRANCH[] = "main";
static const char TASK_ASK_DIGIT_TEXT[] = "0123456789";

static const char *const task_ask_add_names[] = {"issue", "title"};

static const args_keys task_ask_add_keys = {.names = task_ask_add_names, .count = 2, .echo = ARGS_ECHO_NONE,
                                            .before = "unknown argument; the arguments are issue and title",
                                            .after = ""};

static const args_field task_ask_issue_field = {.name = "issue", .missing = "issue is required",
                                                .wrong = "issue must be an integer from 1 to 99999999", .bad = NULL,
                                                .low = 1, .high = TASK_ASK_ISSUE_MAX};

static const args_field task_ask_title_field = {.name = "title", .missing = "title is required",
                                                .wrong = "title must be a string of 1 to 200 bytes", .bad = NULL,
                                                .low = 0, .high = 0};

typedef struct task_ask_digits {
    char bytes[TASK_ASK_DIGITS];
    uint32_t start;
    uint32_t len;
} task_ask_digits;

static task_ask_digits task_ask_digits_of(uint64_t number) {
    task_ask_digits digits = {.start = TASK_ASK_DIGITS, .len = 0};
    uint64_t left = number;
    do {
        digits.start--;
        digits.bytes[digits.start] = TASK_ASK_DIGIT_TEXT[left % TASK_ASK_TEN];
        left /= TASK_ASK_TEN;
    } while (left > 0u && digits.start > 0u);
    digits.len = TASK_ASK_DIGITS - digits.start;
    return digits;
}

static void task_ask_put(unsigned char *tail, uint32_t *place, const void *bytes, uint32_t len) {
    memcpy(tail + *place, bytes, len);
    *place += len;
}

static void task_ask_send(const call_request *call, const task_ask_digits *digits, core_str_t title, ev_out *out) {
    uint32_t title_bytes = core_at_most_u32(title.len, TASK_TITLE_MAX);
    uint32_t place = 0;
    task_asked asked = {.caller_id = call->ticket.person, .issue_ref_bytes = core_at_most_u16(digits->len, TASK_ASK_DIGITS),
                        .repo_bytes = sizeof TASK_ASK_REPO - 1u, .branch_bytes = sizeof TASK_ASK_BRANCH - 1u,
                        .title_bytes = core_at_most_u16(title_bytes, TASK_TITLE_MAX), .priority = TASK_PRIORITY_NORMAL,
                        .source = TASK_SOURCE_CLI};
    uint32_t tail_bytes = digits->len + asked.repo_bytes + asked.branch_bytes + title_bytes;
    unsigned char *tail = task_ask_emit_task_asked(out, &asked, tail_bytes);
    if (tail == NULL) return;
    task_ask_put(tail, &place, digits->bytes + digits->start, digits->len);
    task_ask_put(tail, &place, TASK_ASK_REPO, asked.repo_bytes);
    task_ask_put(tail, &place, TASK_ASK_BRANCH, asked.branch_bytes);
    task_ask_put(tail, &place, title.ptr, title_bytes);
    ev_commit(out);
}

static void task_ask_read_title(args_reader *reader, core_str_t *title) {
    if (args_string(reader, &task_ask_title_field, title) != ARGS_GIVEN) return;
    if (title->len == 0u || title->len > TASK_TITLE_MAX) args_fail(reader, task_ask_title_field.wrong);
}

void task_ask_tool_add(const call_request *call, args_reader *reader, ev_out *out) {
    uint64_t issue;
    core_str_t title = {NULL, 0};
    task_ask_digits digits;
    args_known(reader, &task_ask_add_keys);
    issue = args_u64_or(reader, &task_ask_issue_field, 0);
    task_ask_read_title(reader, &title);
    if (args_failing(reader)) {
        task_ask_refuse(call, core_buf_str(reader->text), out);
        return;
    }
    digits = task_ask_digits_of(issue);
    task_ask_send(call, &digits, title, out);
}
