#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_screen/tests/screen_bench.h"
#include "lib/fmt/said/said.h"

enum { RUN = 1000, NEXT = 2000, FAR = 3, OTHER = 9, LINES = 300, LIST_ROWS = 7, LONG_BYTES = 8192, LETTERS = 300, NARROW_ROW = 66 };

static const char PATCH[] =
    "diff --git a/a.md b/a.md\nindex 1111111..2222222 100644\n--- a/a.md\n+++ b/a.md\n@@ -1 +1,2 @@\n-old\n+new\n+++ b/other.md\n";
static const char SHOWN[] =
    "# 1 diff --git a/a.md b/a.md\n# 2 index 1111111..2222222 100644\n# 3 --- a/a.md\n# 4 +++ b/a.md\n# 5 @@ -1 +1,2 @@\n- 6 old\n+ 7 new\n"
    "+ 8 ++ b/other.md\n";

static char many[LONG_BYTES];
enum { NOTE_SPLIT = RUN_SCREEN_NOTE_MAX - 4 };
static char stored[LONG_BYTES];

static const run_screen_patch *shown(void) {
    return &screen_bench_view()->patch;
}

static void ready_run(ctest_t *test, const char *text) {
    CHECK(test, screen_bench_open());
    CHECK_EQ_I64(test, screen_bench_run(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_begin(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_started(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_ended(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_patch(RUN, text), EVTEST_OK);
}

static bool is_ledger_hash(void) {
    const run_ledger_row *row = run_ledger_find(screen_bench_ledger(), RUN);
    return row != NULL && memcmp(row->patch, shown()->hash, sizeof row->patch) == 0;
}

static void t_a_press_opens_the_stored_patch(ctest_t *test) {
    ready_run(test, PATCH);
    CHECK_EQ_U64(test, shown()->open, 0u);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_PATCH), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_SHOW_READ), 1u);
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_SHOW_PART), 1u);
    CHECK(test, shown()->open == 1u && shown()->status == RUN_SHOW_WHOLE && is_ledger_hash());
    CHECK_EQ_U64(test, shown()->run_id, RUN);
    CHECK_EQ_U64(test, shown()->bytes, sizeof PATCH - 1u);
    CHECK(test, shown()->parts == 1u && shown()->rows == 8u && shown()->marked == 0u && shown()->read.parts == 1u);
    CHECK_EQ_MEM(test, shown()->text, shown()->text_bytes, SHOWN, sizeof SHOWN - 1u);
    CHECK_EQ_I64(test, screen_bench_refold(), EVTEST_OK);
}

static void t_the_log_comes_back(ctest_t *test) {
    ready_run(test, PATCH);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_PATCH), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_show(0, 0, RUN_SHOW_LOG), EVTEST_OK);
    CHECK(test, shown()->open == 0u && screen_bench_kinds(RUN_SHOW_READ) == 0u);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_PATCH), EVTEST_OK);
    CHECK_EQ_U64(test, shown()->open, 1u);
    CHECK_EQ_I64(test, screen_bench_run(NEXT), EVTEST_OK);
    CHECK_EQ_U64(test, shown()->open, 0u);
}

static void t_the_disk_page_opens_without_a_run(ctest_t *test) {
    CHECK(test, screen_bench_open());
    CHECK_EQ_I64(test, screen_bench_show(0, 0, RUN_SHOW_DISK), EVTEST_OK);
    CHECK(test, shown()->open == 1u && shown()->what == RUN_SHOW_DISK && shown()->shown_us == screen_bench_time());
    CHECK(test, screen_bench_kinds(RUN_SHOW_READ) == 0u && screen_bench_kinds(RUN_SAID_READ) == 0u);
    CHECK_EQ_I64(test, screen_bench_refold(), EVTEST_OK);
}

static void t_the_open_disk_page_wakes_once_a_minute(ctest_t *test) {
    CHECK(test, screen_bench_open());
    CHECK_EQ_I64(test, screen_bench_show(0, 0, RUN_SHOW_DISK), EVTEST_OK);
    CHECK(test, screen_bench_wakes_after(1));
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    CHECK(test, screen_bench_wakes_after(RUN_SCREEN_DISK_S));
    CHECK_EQ_I64(test, screen_bench_show(0, 0, RUN_SHOW_LOG), EVTEST_OK);
    CHECK(test, shown()->open == 0u && shown()->shown_us == screen_bench_time());
    CHECK_EQ_I64(test, screen_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_wakes(), 0u);
    CHECK_EQ_I64(test, screen_bench_refold(), EVTEST_OK);
}

static void t_the_disk_page_stays_open(ctest_t *test) {
    ready_run(test, PATCH);
    CHECK_EQ_I64(test, screen_bench_show(0, 0, RUN_SHOW_DISK), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_run(NEXT), EVTEST_OK);
    CHECK(test, shown()->open == 1u && shown()->what == RUN_SHOW_DISK);
    CHECK_EQ_I64(test, screen_bench_restart(), EVTEST_OK);
    CHECK(test, shown()->open == 1u && shown()->what == RUN_SHOW_DISK);
    CHECK_EQ_I64(test, screen_bench_refold(), EVTEST_OK);
}

static void t_the_disk_page_takes_no_part_of_a_patch(ctest_t *test) {
    ready_run(test, PATCH);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_PATCH), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_show(0, 0, RUN_SHOW_DISK), EVTEST_OK);
    CHECK(test, shown()->text_bytes == 0u && shown()->rows == 0u && shown()->read.parts == 1u);
    CHECK(test, !run_screen_opened(screen_bench_view(), run_ledger_find(screen_bench_ledger(), RUN)));
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_PATCH), EVTEST_OK);
    CHECK(test, shown()->what == RUN_SHOW_PATCH && shown()->read.parts == 1u && shown()->rows == 8u);
}

static void check_lost(ctest_t *test, const char *text) {
    ready_run(test, PATCH);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_PATCH), EVTEST_OK);
    screen_bench_tamper(text);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_PATCH), EVTEST_OK);
    CHECK(test, shown()->open == 1u && shown()->status == RUN_SHOW_LOST && is_ledger_hash());
    CHECK(test, shown()->text_bytes == 0u && shown()->rows == 0u && shown()->parts == 0u && shown()->text[0] == '\0');
}

static void t_a_patch_that_does_not_match_shows_no_text(ctest_t *test) {
    check_lost(test, NULL);
    check_lost(test, "diff --git a/b.md b/b.md\n");
}

static void t_a_run_without_a_patch_opens_nothing(ctest_t *test) {
    ready_run(test, PATCH);
    CHECK_EQ_I64(test, screen_bench_show(NEXT, 0, RUN_SHOW_PATCH), EVTEST_OK);
    CHECK(test, shown()->open == 0u && screen_bench_kinds(RUN_SHOW_READ) == 0u);
    CHECK(test, screen_bench_open());
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_PATCH), EVTEST_OK);
    CHECK(test, shown()->open == 0u && screen_bench_kinds(RUN_SHOW_READ) == 0u);
}

static void t_an_unknown_text_opens_nothing(ctest_t *test) {
    run_show_read read = {.run_id = RUN, .bytes = sizeof PATCH - 1u, .source = RUN_SOURCE_SCREEN, .what = OTHER};
    run_show_part part = {.run_id = RUN, .parts = 1, .what = OTHER};
    ready_run(test, PATCH);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, OTHER), EVTEST_OK);
    CHECK(test, shown()->open == 0u && screen_bench_kinds(RUN_SHOW_READ) == 0u);
    CHECK_EQ_I64(test, screen_bench_step(RUN_SHOW_READ, &read, sizeof read), EVTEST_OK);
    CHECK_EQ_U64(test, screen_bench_kinds(RUN_SHOW_PART), 0u);
    CHECK_EQ_I64(test, screen_bench_step(RUN_SHOW_PART, &part, sizeof part), EVTEST_OK);
    CHECK_EQ_U64(test, shown()->open, 0u);
}

static void open_long(ctest_t *test) {
    size_t used = 0;
    for (uint32_t index = 0; index < LINES; index++, used += sizeof "+line\n" - 1u) memcpy(many + used, "+line\n", sizeof "+line\n");
    ready_run(test, many);
}

static void t_a_long_patch_has_parts(ctest_t *test) {
    open_long(test);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 1, RUN_SHOW_PATCH), EVTEST_OK);
    CHECK(test, shown()->part == 1u && shown()->parts == 2u);
    CHECK_EQ_U64(test, shown()->rows, LINES + LIST_ROWS - RUN_SHOW_ROWS_MAX);
    CHECK_EQ_I64(test, screen_bench_show(RUN, FAR, RUN_SHOW_PATCH), EVTEST_OK);
    CHECK_EQ_U64(test, shown()->part, 1u);
}

static void check_read(ctest_t *test, uint32_t part, uint32_t read) {
    CHECK_EQ_I64(test, screen_bench_show(RUN, part, RUN_SHOW_PATCH), EVTEST_OK);
    CHECK(test, shown()->part == part && shown()->read.parts == read);
}

static void t_the_parts_read_are_counted_in_order(ctest_t *test) {
    open_long(test);
    check_read(test, 1, 0);
    check_read(test, 0, 1);
    check_read(test, 0, 1);
    check_read(test, 1, 2);
    check_read(test, 0, 2);
    CHECK_EQ_I64(test, screen_bench_show(0, 0, RUN_SHOW_LOG), EVTEST_OK);
    check_read(test, 0, 2);
    screen_bench_tamper(NULL);
    check_read(test, 0, 0);
    CHECK_EQ_I64(test, screen_bench_refold(), EVTEST_OK);
}

static void check_time(ctest_t *test, uint32_t part) {
    int64_t before = shown()->shown_us;
    CHECK_EQ_I64(test, screen_bench_show(RUN, part, RUN_SHOW_PATCH), EVTEST_OK);
    CHECK(test, shown()->shown_us > before && shown()->shown_us == screen_bench_time());
}

static void t_every_part_shown_has_its_time(ctest_t *test) {
    open_long(test);
    check_time(test, 0);
    check_time(test, 1);
    check_time(test, 1);
    CHECK_EQ_I64(test, screen_bench_show(0, 0, RUN_SHOW_LOG), EVTEST_OK);
    check_time(test, 1);
    CHECK_EQ_I64(test, screen_bench_refold(), EVTEST_OK);
}

static void open_as_an_older_build(ctest_t *test, uint32_t rows) {
    run_show_part old = {.run_id = RUN, .parts = 2, .rows = rows, .status = RUN_SHOW_WHOLE, .what = RUN_SHOW_PATCH};
    old.bytes = shown()->bytes;
    memcpy(old.hash, shown()->hash, sizeof old.hash);
    CHECK_EQ_I64(test, screen_bench_step(RUN_SHOW_PART, &old, sizeof old), EVTEST_OK);
    CHECK(test, shown()->part == 0u && shown()->rows == rows && shown()->read.parts == 1u);
}

static void t_a_restart_forgets_the_opened_parts(ctest_t *test) {
    open_long(test);
    check_read(test, 0, 1);
    open_as_an_older_build(test, RUN_SHOW_ROWS_MAX - 1u);
    CHECK_EQ_I64(test, screen_bench_restart(), EVTEST_OK);
    CHECK(test, shown()->open == 1u && shown()->read.parts == 0u);
    check_read(test, 1, 0);
    check_read(test, 0, 1);
    check_read(test, 1, 2);
    CHECK_EQ_I64(test, screen_bench_restart(), EVTEST_OK);
    CHECK_EQ_U64(test, shown()->read.parts, 0u);
    CHECK_EQ_I64(test, screen_bench_refold(), EVTEST_OK);
}

static core_str_t words(const char *message) {
    said_facts facts = {.mark = said_facts_mark, .message = SAID_MESSAGE, .whole = 1};
    core_buf_t into;
    facts.message_bytes = strlen(message) & UINT32_MAX;
    facts.message_shown = facts.message_bytes;
    (void)core_buf_init(&into, stored, sizeof stored);
    said_put_facts(&into, &facts, message);
    return core_buf_str(&into);
}

static void t_a_run_without_words_opens_no_page(ctest_t *test) {
    ready_run(test, PATCH);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_SAID), EVTEST_OK);
    CHECK(test, shown()->open == 0u && screen_bench_kinds(RUN_SAID_READ) == 0u);
}

static void t_the_words_of_the_agent_leave_the_patch_read(ctest_t *test) {
    ready_run(test, PATCH);
    CHECK_EQ_I64(test, screen_bench_said(RUN, words("All done.")), EVTEST_OK);
    check_read(test, 0, 1);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_SAID), EVTEST_OK);
    CHECK(test, screen_bench_kinds(RUN_SAID_READ) == 1u && screen_bench_kinds(RUN_SHOW_READ) == 0u);
    CHECK_EQ_U64(test, shown()->what, RUN_SHOW_SAID);
    CHECK(test, shown()->status == RUN_SHOW_WHOLE && shown()->read.parts == 1u);
    CHECK(test, strstr(shown()->text, "# The agent's last message, 9 bytes\n All done.\n") != NULL);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_PATCH), EVTEST_OK);
    CHECK_EQ_U64(test, shown()->what, RUN_SHOW_PATCH);
    CHECK(test, shown()->read.parts == 1u && shown()->read.run_id == RUN);
    CHECK_EQ_I64(test, screen_bench_refold(), EVTEST_OK);
}

static void t_a_page_opened_too_early_stays_true(ctest_t *test) {
    run_said_read early = {.run_id = RUN, .source = RUN_SOURCE_SCREEN, .status = RUN_SAID_READING, .claims = RUN_SAID_CLAIMS_NEXT};
    ready_run(test, PATCH);
    CHECK_EQ_I64(test, screen_bench_step(RUN_SAID_READ, &early, sizeof early), EVTEST_OK);
    CHECK(test, shown()->open == 1u && strstr(shown()->text, "was still being read when this page was ") != NULL);
    CHECK_EQ_I64(test, screen_bench_said(RUN, words("All done.")), EVTEST_OK);
    CHECK(test, strstr(shown()->text, "was still being read when this page was ") != NULL);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_SAID), EVTEST_OK);
    CHECK(test, strstr(shown()->text, " All done.\n") != NULL && strstr(shown()->text, "still being read") == NULL);
}

static size_t longest_row(void) {
    size_t most = 0;
    for (const char *row = shown()->text; *row != '\0'; row += strcspn(row, "\n") + 1u) {
        size_t len = strcspn(row, "\n");
        if (len > most) most = len;
    }
    return most;
}

static size_t letters_shown(void) {
    size_t count = 0;
    for (const char *place = shown()->text; *place != '\0'; place++) count += *place == 'W' ? 1u : 0u;
    return count;
}

static void t_the_longest_row_fits_a_narrow_window(ctest_t *test) {
    size_t start = strlen("@@ -0,0 +1 @@\n+");
    memcpy(many, "@@ -0,0 +1 @@\n+", start);
    memset(many + start, 'W', LETTERS);
    many[start + LETTERS] = '\0';
    ready_run(test, many);
    check_read(test, 0, 1);
    CHECK_EQ_U64(test, longest_row(), NARROW_ROW);
    CHECK_EQ_U64(test, letters_shown(), LETTERS);
    CHECK_EQ_I64(test, screen_bench_said(RUN, words(many + start)), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_SAID), EVTEST_OK);
    CHECK(test, longest_row() == NARROW_ROW && letters_shown() == LETTERS);
}

static void t_the_places_to_look_at_reach_the_page(ctest_t *test) {
    ready_run(test, "@@ -0,0 +1,2 @@\n+fine\n+/srv/factory\n");
    check_read(test, 0, 1);
    CHECK(test, shown()->marked == 1u && shown()->lines[0] == 3u && shown()->rows == 4u);
}

static void sent(ctest_t *test, uint64_t run_id, const char *note) {
    static unsigned char payload[sizeof(run_follows) + RUN_NOTE_MAX];
    run_follows follows = {.run_id = run_id, .parent = RUN, .note_bytes = strlen(note) & UINT16_MAX, .tries = 1u};
    memset(follows.base, 'a', sizeof follows.base);
    memcpy(payload, &follows, sizeof follows);
    memcpy(payload + sizeof follows, note, follows.note_bytes);
    CHECK_EQ_I64(test, screen_bench_run(run_id), EVTEST_OK);
    CHECK_EQ_I64(test, screen_bench_step(RUN_FOLLOWS, payload, (sizeof follows + follows.note_bytes) & UINT32_MAX), EVTEST_OK);
}

static void open_note(ctest_t *test, uint64_t run_id) {
    CHECK_EQ_I64(test, screen_bench_show(run_id, 0, RUN_SHOW_NOTE), EVTEST_OK);
    CHECK(test, shown()->open == 1u && shown()->what == RUN_SHOW_NOTE && shown()->run_id == run_id);
}

static void t_a_sent_note_is_shown_as_typed(ctest_t *test) {
    ready_run(test, PATCH);
    sent(test, NEXT, "Count the ticket once.\n# not a heading");
    open_note(test, NEXT);
    CHECK(test, shown()->status == RUN_SHOW_WHOLE && shown()->parts == 1u);
    static const char drawn[] = " Count the ticket once.\n # not a heading\n";
    CHECK_EQ_MEM(test, shown()->text, shown()->text_bytes, drawn, sizeof drawn - 1u);
    CHECK_EQ_I64(test, screen_bench_refold(), EVTEST_OK);
}

static void t_a_run_that_followed_nothing_has_no_note(ctest_t *test) {
    ready_run(test, PATCH);
    CHECK_EQ_I64(test, screen_bench_show(RUN, 0, RUN_SHOW_NOTE), EVTEST_OK);
    CHECK(test, shown()->open == 0u && screen_bench_kinds(RUN_SHOW_PART) == 0u);
}

static void t_a_long_note_is_cut_between_letters(ctest_t *test) {
    ready_run(test, PATCH);
    memset(many, 'a', NOTE_SPLIT);
    memcpy(many + NOTE_SPLIT, "\xd0\xb9 and more", sizeof "\xd0\xb9 and more");
    sent(test, NEXT, many);
    CHECK_EQ_U64(test, run_screen_note_of(screen_bench_view(), NEXT)->bytes, RUN_SCREEN_NOTE_MAX - 1u);
    CHECK(test, strncmp(run_screen_note_of(screen_bench_view(), NEXT)->text + NOTE_SPLIT, "...", 3u) == 0);
    many[RUN_SCREEN_NOTE_MAX] = '\0';
    sent(test, NEXT, many);
    CHECK_EQ_U64(test, run_screen_note_of(screen_bench_view(), NEXT)->bytes, RUN_SCREEN_NOTE_MAX);
    CHECK_EQ_U64(test, run_screen_note_of(screen_bench_view(), NEXT)->cut, 0u);
}

static void t_the_four_newest_notes_are_kept(ctest_t *test) {
    ready_run(test, PATCH);
    for (uint32_t index = 0; index <= RUN_SCREEN_NOTES; index++) sent(test, (uint64_t)NEXT + index, "a note");
    CHECK(test, run_screen_note_of(screen_bench_view(), NEXT) == NULL);
    CHECK(test, run_screen_note_of(screen_bench_view(), (uint64_t)NEXT + 1u) != NULL);
    open_note(test, NEXT);
    CHECK(test, shown()->status == RUN_SHOW_LOST && shown()->text_bytes == 0u);
}

static void t_a_note_of_line_ends_fits_the_page(ctest_t *test) {
    ready_run(test, PATCH);
    memset(many, '\n', RUN_NOTE_MAX);
    many[RUN_NOTE_MAX] = '\0';
    sent(test, NEXT, many);
    open_note(test, NEXT);
    CHECK(test, shown()->status == RUN_SHOW_WHOLE && shown()->parts == 1u);
    CHECK(test, shown()->text_bytes > RUN_SCREEN_NOTE_MAX && strstr(shown()->text, "...") != NULL);
}

static void check_text_gone(ctest_t *test) {
    CHECK(test, shown()->open == 1u && shown()->status == RUN_SHOW_LOST && shown()->text_bytes == 0u && shown()->rows == 0u);
    CHECK(test, strstr(shown()->text, "secret words") == NULL);
    CHECK_EQ_U64(test, run_screen_note_of(screen_bench_view(), NEXT)->bytes, 0u);
    CHECK_EQ_U64(test, run_screen_note_of(screen_bench_view(), NEXT)->text[0], 0u);
}

static void t_a_refusal_takes_the_note_off_the_open_page(ctest_t *test) {
    run_brief_failed failed = {.run_id = NEXT, .step = 1u, .reason = RUN_BRIEF_WHY_SECRET};
    run_show_part late = {.run_id = NEXT, .parts = 1u, .text_bytes = sizeof " secret words\n" - 1u, .what = RUN_SHOW_NOTE};
    unsigned char payload[sizeof late + sizeof " secret words\n" - 1u];
    uint64_t drawn;
    ready_run(test, PATCH);
    sent(test, NEXT, "secret words");
    open_note(test, NEXT);
    drawn = shown()->key;
    CHECK(test, shown()->text_bytes > 0u);
    CHECK_EQ_I64(test, screen_bench_step(RUN_BRIEF_FAILED, &failed, sizeof failed), EVTEST_OK);
    CHECK(test, shown()->key != drawn);
    check_text_gone(test);
    memcpy(payload, &late, sizeof late);
    memcpy(payload + sizeof late, " secret words\n", late.text_bytes);
    CHECK_EQ_I64(test, screen_bench_step(RUN_SHOW_PART, payload, sizeof payload), EVTEST_OK);
    check_text_gone(test);
}

static bool state_holds(const char *words) {
    const unsigned char *bytes = (const void *)screen_bench_view();
    size_t len = strlen(words);
    for (size_t offset = 0; offset + len <= sizeof(run_view); offset++) {
        if (memcmp(bytes + offset, words, len) == 0) return true;
    }
    return false;
}

static void refused_after(ctest_t *test, uint8_t what_closes, uint64_t run_id) {
    run_brief_failed failed = {.run_id = NEXT, .step = 1u, .reason = RUN_BRIEF_WHY_SECRET};
    ready_run(test, PATCH);
    sent(test, NEXT, "secret words");
    open_note(test, NEXT);
    if (what_closes != 0u) CHECK_EQ_I64(test, screen_bench_show(run_id, 0, what_closes), EVTEST_OK);
    else CHECK_EQ_I64(test, screen_bench_run((uint64_t)NEXT + 1u), EVTEST_OK);
    CHECK(test, state_holds("secret words"));
    CHECK_EQ_I64(test, screen_bench_step(RUN_BRIEF_FAILED, &failed, sizeof failed), EVTEST_OK);
    CHECK(test, !state_holds("secret words"));
}

static void t_a_refusal_after_the_page_closed_leaves_no_word_in_the_state(ctest_t *test) {
    refused_after(test, RUN_SHOW_LOG, 0u);
    refused_after(test, RUN_SHOW_LOG, NEXT);
    refused_after(test, RUN_SHOW_LOG, (uint64_t)NEXT + 1u);
    refused_after(test, RUN_SHOW_DISK, 0u);
    refused_after(test, 0u, 0u);
}

static void t_the_next_follow_up_closes_an_open_note(ctest_t *test) {
    ready_run(test, PATCH);
    sent(test, NEXT, "the first");
    open_note(test, NEXT);
    for (uint32_t index = 1; index <= RUN_SCREEN_NOTES; index++) sent(test, (uint64_t)NEXT + index, "a later one");
    CHECK(test, shown()->open == 0u);
    open_note(test, NEXT);
    CHECK(test, shown()->status == RUN_SHOW_LOST && shown()->text_bytes == 0u);
    open_note(test, (uint64_t)NEXT + RUN_SCREEN_NOTES);
    CHECK_EQ_MEM(test, shown()->text, shown()->text_bytes, " a later one\n", sizeof " a later one\n" - 1u);
}

static void t_a_retry_of_a_follow_up_has_no_note(ctest_t *test) {
    run_answered retried = {.run_id = (uint64_t)NEXT + 1u, .issue = SCREEN_BENCH_ISSUE, .verb = RUN_VERB_RETRY,
                            .source = RUN_SOURCE_SCREEN, .answer = RUN_ANSWER_TAKEN};
    const run_ledger_row *row;
    ready_run(test, PATCH);
    sent(test, NEXT, "a note");
    CHECK_EQ_I64(test, screen_bench_reply(&retried), EVTEST_OK);
    row = run_ledger_find(screen_bench_ledger(), retried.run_id);
    CHECK(test, row != NULL && row->parent == 0u);
    CHECK_EQ_I64(test, screen_bench_show(retried.run_id, 0, RUN_SHOW_NOTE), EVTEST_OK);
    CHECK(test, shown()->open == 0u && screen_bench_kinds(RUN_SHOW_PART) == 0u);
}

static void check_withheld(ctest_t *test, uint8_t reason) {
    run_brief_failed failed = {.run_id = NEXT, .step = 1u, .reason = reason};
    ready_run(test, PATCH);
    sent(test, NEXT, "a note with something in it");
    CHECK_EQ_I64(test, screen_bench_step(RUN_BRIEF_FAILED, &failed, sizeof failed), EVTEST_OK);
    open_note(test, NEXT);
    CHECK(test, shown()->status == RUN_SHOW_LOST && shown()->text_bytes == 0u && shown()->text[0] == '\0');
}

static void t_a_note_the_scan_did_not_pass_is_not_shown(ctest_t *test) {
    check_withheld(test, RUN_BRIEF_WHY_SECRET);
    check_withheld(test, RUN_BRIEF_WHY_UNCHECKED);
}

CTEST_SUITE("run_show",
            {"a_closed_page_keeps_no_refused_word", t_a_refusal_after_the_page_closed_leaves_no_word_in_the_state},
            {"a_refusal_takes_the_note_off_the_open_page", t_a_refusal_takes_the_note_off_the_open_page},
            {"the_next_follow_up_closes_an_open_note", t_the_next_follow_up_closes_an_open_note},
            {"a_retry_of_a_follow_up_has_no_note", t_a_retry_of_a_follow_up_has_no_note},
            {"a_sent_note_is_shown_as_typed", t_a_sent_note_is_shown_as_typed},
            {"a_run_that_followed_nothing_has_no_note", t_a_run_that_followed_nothing_has_no_note},
            {"a_long_note_is_cut_between_letters", t_a_long_note_is_cut_between_letters},
            {"the_four_newest_notes_are_kept", t_the_four_newest_notes_are_kept},
            {"a_note_of_line_ends_fits_the_page", t_a_note_of_line_ends_fits_the_page},
            {"a_note_the_scan_did_not_pass_is_not_shown", t_a_note_the_scan_did_not_pass_is_not_shown},
            {"a_press_opens_the_stored_patch", t_a_press_opens_the_stored_patch},
            {"the_log_comes_back", t_the_log_comes_back},
            {"the_disk_page_opens_without_a_run", t_the_disk_page_opens_without_a_run},
            {"the_open_disk_page_wakes_once_a_minute", t_the_open_disk_page_wakes_once_a_minute},
            {"the_disk_page_stays_open", t_the_disk_page_stays_open},
            {"the_disk_page_takes_no_part_of_a_patch", t_the_disk_page_takes_no_part_of_a_patch},
            {"a_patch_that_does_not_match_shows_no_text", t_a_patch_that_does_not_match_shows_no_text},
            {"a_run_without_a_patch_opens_nothing", t_a_run_without_a_patch_opens_nothing},
            {"an_unknown_text_opens_nothing", t_an_unknown_text_opens_nothing},
            {"a_long_patch_has_parts", t_a_long_patch_has_parts},
            {"the_longest_row_fits_a_narrow_window", t_the_longest_row_fits_a_narrow_window},
            {"the_parts_read_are_counted_in_order", t_the_parts_read_are_counted_in_order},
            {"every_part_shown_has_its_time", t_every_part_shown_has_its_time},
            {"a_restart_forgets_the_opened_parts", t_a_restart_forgets_the_opened_parts},
            {"a_run_without_words_opens_no_page", t_a_run_without_words_opens_no_page},
            {"the_words_of_the_agent_leave_the_patch_read", t_the_words_of_the_agent_leave_the_patch_read},
            {"a_page_opened_too_early_stays_true", t_a_page_opened_too_early_stays_true},
            {"the_places_to_look_at_reach_the_page", t_the_places_to_look_at_reach_the_page})
