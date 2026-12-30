#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/tests/posting_sheet_kit.h"
#include "systems/posting/system/tests/posting_sheet_rows.h"
#include "systems/posting/system/tests/posting_sheet_states.h"

enum { STATES_BOT = 1, STATES_WAIT_S = 18000, STATES_LAST_S = 1200, STATES_LINE = 512, STATES_STAMP = 5, STATES_ROUNDS = 3,
       STATES_SOON = POSTING_BENCH_START_UTC + 600 };

enum { STATES_NOTHING = 0, STATES_AFTER_SCHEDULE = 1, STATES_BY_ITSELF = 2 };

enum { STATES_BATCH = SHEET_ROWS_SELF | SHEET_ROWS_AGAIN_SELF | SHEET_ROWS_HELD };

static const char STATES_PICTURE[] = "https://media.example.test/poster.jpg";
static const char *const STATES_NAMES[] = {"poster"};
static char sheet_states_before[SHEET_KIT_TEXT];
static char sheet_states_after[SHEET_KIT_TEXT];

static e2e_post_spec sheet_states_spec(void) {
    return (e2e_post_spec){.num = APPROVAL_KIT_EVENT, .channel = STATES_BOT, .mode = 1, .has_image = 1, .image_count = 1, .variants = STATES_NAMES,
                           .text = "Come and dance", .event_after_s = SHEET_ROWS_START - POSTING_BENCH_START_UTC};
}

static void sheet_states_sent(ctest_t *test) {
    e2e_post_spec spec = sheet_states_spec();
    spec.due_utc = STATES_SOON;
    sheet_kit_done(test, e2e_schedule_to_due(approval_kit_bench(), &spec));
    approval_kit_run_to_call(test);
}

static void sheet_states_withdrawn(ctest_t *test, uint16_t state) {
    sheet_states_sent(test);
    if (state == SHEET_ROWS_DOWN) {
        approval_kit_answer(test, sheet_rows_live_answer());
        approval_kit_run_to_call(test);
        sheet_kit_set_channel(test, STATES_BOT, (e2e_chan_spec){.mode = 1, .service = STATES_BOT, .flags = EDITORIAL_CHAN_CAN_EDIT, .image_max = 4});
    }
    if (state == SHEET_ROWS_TAKING) {
        approval_kit_answer(test, sheet_rows_live_answer());
        approval_kit_run_to_call(test);
    }
    posting_kit_true(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""), __LINE__);
    if (state == SHEET_ROWS_TAKING) approval_kit_run_to_call(test);
    posting_kit_true(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and dance till late\""), __LINE__);
}

static void sheet_states_live(ctest_t *test) {
    sheet_states_sent(test);
    approval_kit_answer(test, sheet_rows_live_answer());
    approval_kit_run_to_call(test);
    posting_kit_true(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and dance till late\""), __LINE__);
}

static void sheet_states_again(ctest_t *test) {
    char more[64];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)STATES_SOON);
    posting_kit_true(test, approval_kit_approve(test) && approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more), __LINE__);
    sheet_kit_chat(test, STATES_BOT);
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
    posting_kit_u64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE, __LINE__);
}

static void sheet_states_changing(ctest_t *test) {
    posting_kit_true(test, approval_kit_approve(test), __LINE__);
    approval_kit_run_to_call(test);
    posting_kit_true(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and dance till morning\""), __LINE__);
}

void sheet_states_open(ctest_t *test, uint16_t state) {
    const e2e_post_spec spec = sheet_states_spec();
    approval_kit_open(test, STATES_BOT, SHEET_KIT_CAN);
    sheet_kit_starts_at(test, SHEET_ROWS_START);
    sheet_kit_done(test, e2e_set_route(approval_kit_bench(), SHEET_KIT_ROUTE, STATES_BOT, "en"));
    sheet_kit_image(test, STATES_PICTURE);
    sheet_kit_rhythm(test, STATES_BOT, SHEET_ROWS_HOUR);
    if ((state & SHEET_ROWS_ONLINE) != 0) sheet_states_live(test);
    else if ((state & SHEET_ROWS_WITHDRAWN) != 0) sheet_states_withdrawn(test, state);
    else sheet_kit_done(test, e2e_send_draft(approval_kit_bench(), &spec));
    if ((state & SHEET_ROWS_LOST) != 0) sheet_states_again(test);
    if ((state & STATES_BATCH) != 0) sheet_kit_batch(test, STATES_BOT, 1);
    if (state == SHEET_ROWS_HELD) sheet_rows_other_draft(test);
    if (state == SHEET_ROWS_CHANGING) sheet_states_changing(test);
}

static bool sheet_states_starts(const char *line, const char *with) {
    return strncmp(line, with, strlen(with)) == 0;
}

static const char STATES_SETTLE_HEAD[] =
    "settle first: an earlier change of this post has no answer yet; call resolve with pub_id=";
static const char STATES_SETTLE_TAIL[] = ", then decide about the new text";
static const char STATES_LOOK_REJECTED[] =
    "look first: the channel has rejected the message that is online "
    "and does not say whether an older version is there; "
    "open the channel and look, then decide about the new text";
static const char STATES_LOOK_CLOSED[] =
    "look first: the service says that it no longer has the message, and Simple has closed it; "
    "the new text goes out as a new post; "
    "if you see the message on the channel all the same, delete it there by hand before you approve";
static const char STATES_LOOK_CLOSED_BEGUN[] =
    "look first: the service says that it no longer has the message, and Simple has closed it; "
    "if you see the message on the channel all the same, delete it there by hand";

static bool sheet_states_is_hex_id(const char *text) {
    for (size_t idx = 0u; idx < 32u; idx++) {
        const unsigned char symbol = (unsigned char)text[idx];
        bool is_digit = symbol >= '0' && symbol <= '9';
        bool is_lower = symbol >= 'a' && symbol <= 'f';
        if (!is_digit && !is_lower) return false;
    }
    return true;
}

static bool sheet_states_is_end(const char *text) {
    return text[0] == '\0' || (text[0] == '\n' && text[1] == '\0');
}

static bool sheet_states_exact(const char *line, const char *sentence) {
    size_t len = strlen(sentence);
    return strncmp(line, sentence, len) == 0 && sheet_states_is_end(line + len);
}

static bool sheet_states_with_id(const char *line, const char *head, const char *tail) {
    size_t head_len = strlen(head);
    size_t tail_len = strlen(tail);
    if (strncmp(line, head, head_len) != 0) return false;
    if (!sheet_states_is_hex_id(line + head_len)) return false;
    if (strncmp(line + head_len + 32u, tail, tail_len) != 0) return false;
    return sheet_states_is_end(line + head_len + 32u + tail_len);
}

bool sheet_states_tells_of_the_older_message(const char *line) {
    if (sheet_states_with_id(line, STATES_SETTLE_HEAD, STATES_SETTLE_TAIL)) return true;
    if (sheet_states_exact(line, STATES_LOOK_REJECTED)) return true;
    if (sheet_states_exact(line, STATES_LOOK_CLOSED)) return true;
    return sheet_states_exact(line, STATES_LOOK_CLOSED_BEGUN);
}

static bool sheet_states_only_reports(const char *line) {
    return sheet_states_starts(line, "pub ") || sheet_states_starts(line, "publications:") ||
           sheet_states_starts(line, "more_publications=") || sheet_states_tells_of_the_older_message(line);
}

static const char *sheet_states_line(const char *text, char line[STATES_LINE]) {
    line[0] = '\0';
    while (*text != '\0') {
        const char *end = strchr(text, '\n');
        const size_t len = end == NULL ? strlen(text) : (size_t)(end - text);
        const size_t used = len < STATES_LINE - 1u ? len : STATES_LINE - 1u;
        memcpy(line, text, used);
        line[used] = '\0';
        text += len + (end == NULL ? 0u : 1u);
        if (!sheet_states_only_reports(line)) return text;
        line[0] = '\0';
    }
    return NULL;
}

static bool sheet_states_is_day(const char *text) {
    static const char *const days[] = {"Monday, ", "Tuesday, ", "Wednesday, ", "Thursday, ", "Friday, ", "Saturday, ", "Sunday, "};
    for (size_t index = 0; index < sizeof days / sizeof days[0]; index++) {
        if (sheet_states_starts(text, days[index])) return true;
    }
    return false;
}

static void sheet_states_drop(char *text, size_t len) {
    memmove(text, text + len, strlen(text + len) + 1u);
}

static void sheet_states_drop_dates(char *line) {
    static const char hour[] = " at ";
    for (char *next = line; *next != '\0'; next++) {
        const char *clock = sheet_states_is_day(next) ? strstr(next, hour) : NULL;
        if (clock != NULL) sheet_states_drop(next, (size_t)(clock - next) + sizeof hour - 1u + STATES_STAMP);
    }
}

static void sheet_states_first_day_only(char *line, bool in_period) {
    char *day = line;
    while (*day != '\0' && !sheet_states_is_day(day)) day++;
    if (*day == '\0') return;
    if (!in_period) day = strstr(day, " at ");
    if (day != NULL) *day = '\0';
}

static void sheet_states_drop_what_may_move(char *line, bool in_period) {
    char *found;
    static const char latest[] = " with the week's batch, at the latest";
    if (sheet_states_starts(line, "proposed: ")) sheet_states_first_day_only(line, in_period);
    if (!sheet_states_starts(line, "after approve: ")) return;
    sheet_states_drop_dates(line);
    found = strstr(line, latest);
    if (found != NULL) sheet_states_drop(found, sizeof latest - 1u);
}

bool sheet_states_compare_texts(const char *before, const char *after, bool in_period) {
    static char lines[2][STATES_LINE];
    const char *left = before;
    const char *right = after;
    while (left != NULL && right != NULL) {
        left = sheet_states_line(left, lines[0]);
        right = sheet_states_line(right, lines[1]);
        sheet_states_drop_what_may_move(lines[0], in_period);
        sheet_states_drop_what_may_move(lines[1], in_period);
        if (strcmp(lines[0], lines[1]) != 0) return false;
    }
    return left == right;
}

static bool sheet_states_reads_same(bool in_period) {
    return sheet_states_compare_texts(sheet_states_before, sheet_states_after, in_period);
}

static uint32_t sheet_states_promise(void) {
    const char *line = strstr(sheet_states_before, "\nafter approve: ");
    static char said[STATES_LINE];
    if (line == NULL) return STATES_NOTHING;
    if (sheet_states_line(line + 1, said) == NULL) return STATES_NOTHING;
    if (strstr(said, "nothing goes out while") != NULL || strstr(said, "somebody has to put it up") != NULL) return STATES_NOTHING;
    if (strstr(said, "goes out by itself") != NULL) return STATES_BY_ITSELF;
    return strstr(said, "it still has to be scheduled") != NULL ? STATES_AFTER_SCHEDULE : STATES_NOTHING;
}

static uint32_t sheet_states_calls(void) {
    return e2e_area_count_request_text(approval_kit_bench(), "Come and");
}

static int64_t sheet_states_left_s(void) {
    return SHEET_ROWS_START - STATES_LAST_S - POSTING_BENCH_START_UTC - (int64_t)approval_kit_bench()->tick_at_s;
}

static void sheet_states_wait(ctest_t *test) {
    approval_kit_run_to_call(test);
    while (sheet_states_left_s() > 0) {
        const uint32_t step = sheet_states_left_s() < STATES_WAIT_S ? posting_kit_seconds(sheet_states_left_s()) : STATES_WAIT_S;
        sheet_kit_done(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, step));
        sheet_kit_done(test, e2e_tick_channels(approval_kit_bench(), 1));
    }
}

static void sheet_states_goes_as_read(ctest_t *test, uint32_t promise) {
    const uint32_t calls = sheet_states_calls();
    const uint32_t alone = promise == STATES_BY_ITSELF ? 1u : 0u;
    bool is_planned;
    sheet_states_wait(test);
    posting_kit_u64(test, sheet_states_calls() - calls, alone, __LINE__);
    is_planned = approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
    for (uint32_t round = 0; round < STATES_ROUNDS; round++) approval_kit_run_to_call(test);
    posting_kit_u64(test, sheet_states_calls() - calls, promise == STATES_AFTER_SCHEDULE && is_planned ? 1u : alone, __LINE__);
}

void sheet_states_show(ctest_t *test) {
    sheet_kit_read(test, sheet_states_before);
}

sheet_states_given sheet_states_give(ctest_t *test, bool in_period) {
    static char old[SHEET_KIT_HEX + 1];
    sheet_states_given given;
    memcpy(old, sheet_kit_hash(), SHEET_KIT_HEX);
    posting_kit_true(test, sheet_kit_look(test, sheet_states_after), __LINE__);
    given.ended = memcmp(old, sheet_kit_hash(), SHEET_KIT_HEX) != 0;
    given.is_taken = sheet_kit_give_back(test, old, in_period);
    given.reads_same = sheet_states_reads_same(in_period);
    sheet_states_goes_as_read(test, given.is_taken ? sheet_states_promise() : STATES_NOTHING);
    return given;
}
