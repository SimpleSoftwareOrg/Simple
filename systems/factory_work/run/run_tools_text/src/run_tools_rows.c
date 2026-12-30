#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_tools_text/run_tools_text.h"
#include "lib/fmt/said/said.h"

enum { ROWS_SECOND_MS = 1000, ROWS_DOLLAR = 1000000, ROWS_TENTH = 100000, ROWS_TEN = 10 };

static const char *const token_words[RUN_AGENT_TOKEN_KINDS] = {"input ", ", output ", ", reasoning ", ", cache read ",
                                                               ", cache write "};

typedef struct verb_word {
    const char *word;
    uint8_t verb;
    uint8_t reserved[7];
} verb_word;

static const verb_word verb_words[] = {{.word = "stop", .verb = RUN_VERB_STOP},
                                       {.word = "publish", .verb = RUN_VERB_PUBLISH},
                                       {.word = "discard", .verb = RUN_VERB_DISCARD},
                                       {.word = "retry", .verb = RUN_VERB_RETRY}};

static bool has_patch(const run_ledger_row *row) {
    return row->files > 0u || row->patch_bytes > 0u || row->verdict != RUN_PATCH_GOOD;
}

static void say_state(core_buf_t *text, const run_ledger_row *row) {
    run_tools_put(text, run_tools_state_word(row));
    if (row->stage == RUN_STAGE_NONE) return;
    run_tools_put(text, row->phase == RUN_PHASE_FAILED ? " at " : ", failed at ");
    run_tools_put(text, run_tools_stage_word(row->stage));
    run_tools_put(text, " (");
    run_tools_put(text, run_tools_reason_word(row->stage, row->reason));
    run_tools_put(text, ")");
}

static void say_unfinished(core_buf_t *text, const run_ledger_row *row) {
    if (run_ledger_unfinished(row) == RUN_ENDING_NONE) return;
    run_tools_put(text, "\n");
    run_tools_put(text, run_tools_unfinished_word(row));
}

static void say_counts(core_buf_t *text, const run_ledger_row *row) {
    run_tools_put_number(text, "", row->files, row->files == 1u ? " file" : " files");
    run_tools_put_number(text, " +", row->added, "");
    run_tools_put_number(text, " -", row->removed, "");
}

static void say_verdict(core_buf_t *text, const run_ledger_row *row) {
    if (row->verdict == RUN_PATCH_GOOD) return;
    run_tools_put(text, ", patch refused (");
    run_tools_put(text, run_tools_verdict_word(row->verdict));
    run_tools_put(text, ")");
}

static void say_pull_head(core_buf_t *text, const run_ledger_row *row) {
    run_tools_put_number(text, "#", row->pull, " ");
    run_tools_put(text, run_tools_pull_word(row->pull_state));
    if (run_ledger_conflicts(row)) run_tools_put(text, ", conflicts with main");
}

static void say_short_pull(core_buf_t *text, const run_ledger_row *row) {
    run_tools_put(text, ", ");
    say_pull_head(text, row);
    if (row->total == 0u) return;
    run_tools_put_number(text, run_ledger_conflicts(row) ? ", " : " ", row->passed, "/");
    core_buf_put_u64(text, row->total);
}

static void say_short(core_buf_t *text, const run_tools_row_view *asked, const run_ledger_row *row) {
    run_tools_put_number(text, "run ", row->run_id, "");
    run_tools_put_number(text, ": issue ", row->issue, "");
    run_tools_put_project(text, " of project ", asked->projects, run_ledger_project(row));
    run_tools_put(text, ", ");
    say_state(text, row);
    if (row->outcome != 0u && run_ledger_ending(row) == RUN_ENDING_NONE) {
        bool unfinished = run_ledger_unfinished(row) != RUN_ENDING_NONE;
        run_tools_put(text, ", ");
        run_tools_put(text, unfinished ? run_tools_unfinished_word(row) : run_tools_outcome_word(row));
    }
    if (has_patch(row)) {
        run_tools_put(text, ", ");
        say_counts(text, row);
        say_verdict(text, row);
    }
    run_tools_put_number(text, ", ", run_ledger_seconds(row, asked->now_us), " s");
    if (row->pull != 0u) say_short_pull(text, row);
}

void run_tools_say_runs(core_buf_t *text, const run_tools_row_view *asked) {
    const run_ledger_book *book = asked->book;
    uint32_t used = book == NULL ? 0 : book->used;
    if (used > RUN_LEDGER_ROWS) used = RUN_LEDGER_ROWS;
    if (used == 0u) run_tools_put(text, "no runs");
    for (uint32_t shown = 0; shown < used && shown < RUN_TOOLS_RUNS_SHOWN; shown++) {
        if (shown > 0u) run_tools_put(text, "\n");
        say_short(text, asked, &book->rows[used - shown - 1u]);
    }
    if (used > RUN_TOOLS_RUNS_SHOWN) {
        run_tools_put_number(text, "\n(", (uint64_t)used - RUN_TOOLS_RUNS_SHOWN, " older runs not shown)");
    }
}

static void say_life(core_buf_t *text, const run_ledger_row *row, int64_t now_us) {
    run_tools_put_number(text, "\ntime: ", run_ledger_seconds(row, now_us), " s");
    if (row->wall_limit_ms > 0u) run_tools_put_number(text, " of at most ", row->wall_limit_ms / ROWS_SECOND_MS, " s");
    if (row->step_limit > 0u) run_tools_put_number(text, "\nstep limit: ", row->step_limit, "");
    if (row->outcome == 0u) return;
    run_tools_put(text, "\noutcome: ");
    run_tools_put(text, run_tools_outcome_word(row));
    run_tools_put(text, "\ncause: ");
    if (run_ledger_ran_out(row)) run_tools_put_number(text, "the limit of ", row->step_limit, " steps was reached");
    else run_tools_put(text, run_ledger_went_silent(row) ? "the agent went silent" : run_tools_cause_word(row->cause));
    run_tools_put(text, "\nexit code: ");
    run_tools_put_signed(text, row->exit_code);
}

static bool has_tokens(const run_ledger_row *row) {
    for (uint32_t kind = 0; kind < RUN_AGENT_TOKEN_KINDS; kind++) {
        if (row->tokens[kind] > 0u) return true;
    }
    return false;
}

static void say_cost(core_buf_t *text, const run_ledger_row *row) {
    uint64_t rest = row->cost_micro % ROWS_DOLLAR;
    run_tools_put(text, "\ntokens: ");
    for (uint32_t kind = 0; kind < RUN_AGENT_TOKEN_KINDS; kind++) {
        run_tools_put_number(text, token_words[kind], row->tokens[kind], "");
    }
    if (row->cost_micro == 0u && has_tokens(row)) {
        run_tools_put(text, "\ncost: the provider reports no cost");
        return;
    }
    run_tools_put_number(text, "\ncost: ", row->cost_micro / ROWS_DOLLAR, ".");
    for (uint64_t unit = ROWS_TENTH; unit > 0u; unit /= ROWS_TEN) core_buf_put_u64(text, rest / unit % ROWS_TEN);
    run_tools_put(text, " USD");
}

static void say_result(core_buf_t *text, const run_ledger_row *row) {
    run_tools_put(text, "\nbase: ");
    if (row->base[0] == 0) run_tools_put(text, "none yet");
    else core_buf_put(text, row->base, sizeof row->base);
    run_tools_put(text, "\npatch: ");
    if (has_patch(row)) {
        say_counts(text, row);
        run_tools_put_number(text, ", ", row->patch_bytes, " bytes");
        if (run_ledger_has_patch(row)) {
            run_tools_put(text, ", hash ");
            run_tools_put_hash(text, row->patch);
        }
        say_verdict(text, row);
    } else {
        run_tools_put(text, "none");
    }
    run_tools_put(text, row->has_report != 0u ? "\nreport: yes" : "\nreport: no");
}

void run_tools_say_answers(core_buf_t *text, const run_ledger_row *row) {
    if ((row->met | row->not_met | row->not_checked) == 0u) {
        run_tools_put(text, "No answers to the Done-when items were read from the agent's report");
        return;
    }
    run_tools_put_number(text, "The agent says: ", row->met, " met, ");
    run_tools_put_number(text, "", row->not_met, " not met, ");
    run_tools_put_number(text, "", row->not_checked, " not checked");
}

static const char *message_word(uint8_t message) {
    static const char *const words[] = {"no last message", "a last message", "a hidden message", "an unknown end"};
    return message < sizeof words / sizeof words[0] ? words[message] : words[SAID_MESSAGE_LOST];
}

static const char *unread_word(uint8_t status) {
    if (status == RUN_SAID_READING) return "The agent's output is being read";
    if (status == RUN_SAID_UNREAD) return "The agent's output could not be read and checked for the model key, so it is not shown";
    if (status == RUN_SAID_BUSY) return "The agent's output was not read: too many programs were running";
    if (status == RUN_SAID_RESTARTED) return "The agent's output was not read: the factory restarted first";
    return "The agent's output was not read: an older version made the run, or too many were open";
}

static void put_least(core_buf_t *text, const run_ledger_said *said, uint32_t count) {
    bool least = said->status != RUN_SAID_WHOLE || count >= UINT16_MAX;
    run_tools_put_number(text, least ? "at least " : "", count, "");
}

void run_tools_say_said(core_buf_t *text, const run_ledger_row *row) {
    if (run_ledger_never_started(row)) {
        run_tools_put(text, "The agent did not start, so it said nothing");
        return;
    }
    if (!run_ledger_has_said(row)) {
        run_tools_put(text, unread_word(row->said.status));
        return;
    }
    run_tools_put(text, "According to the agent's output: ");
    run_tools_put(text, message_word(row->said.message));
    run_tools_put(text, ", ");
    put_least(text, &row->said, row->said.commands);
    run_tools_put(text, row->said.commands == 1u ? " command" : " commands");
    if (row->said.commands == 0u) return;
    run_tools_put(text, ", ");
    put_least(text, &row->said, row->said.failed);
    run_tools_put(text, " failed");
}

static void say_words(core_buf_t *text, const run_ledger_row *row) {
    if (row->outcome == 0u && row->said.status == 0u) return;
    run_tools_put(text, "\n");
    run_tools_say_said(text, row);
}

static void say_answers(core_buf_t *text, const run_ledger_row *row) {
    if (!has_patch(row)) return;
    run_tools_put(text, "\n");
    run_tools_say_answers(text, row);
}

static void say_pull(core_buf_t *text, const run_ledger_row *row) {
    run_tools_put(text, "\npull request: ");
    if (row->pull == 0u) {
        run_tools_put(text, "none");
        return;
    }
    say_pull_head(text, row);
    run_tools_put_number(text, ", checks: ", row->passed, " of ");
    run_tools_put_number(text, "", row->total, " passed, ");
    run_tools_put_number(text, "", row->failed, " failed");
}

bool run_tools_working(const run_ledger_row *row) {
    return row->phase == RUN_PHASE_PREPARING || row->phase == RUN_PHASE_RUNNING || row->phase == RUN_PHASE_HARVESTING ||
           row->phase == RUN_PHASE_PUBLISHING || row->phase == RUN_PHASE_DISCARDING;
}

bool run_tools_say_unchanged(core_buf_t *text, const char *before, const run_ledger_book *book, const run_ledger_row *row) {
    if (!run_ledger_unchanged(book, row)) return false;
    run_tools_put(text, before);
    run_tools_put_number(text, "No change against run ", row->parent, "");
    return true;
}

static void say_chain(core_buf_t *text, const run_tools_row_view *asked) {
    const run_ledger_row *follower = run_ledger_follower(asked->book, asked->row->run_id);
    if (asked->row->parent != 0u) {
        run_tools_put_number(text, "\ncontinues: run ", asked->row->parent, ", try ");
        run_tools_put_number(text, "", asked->row->tries, " of ");
        core_buf_put_u64(text, RUN_TRIES_MAX);
    }
    if (follower != NULL) run_tools_put_number(text, "\ncontinued by: run ", follower->run_id, "");
    (void)run_tools_say_unchanged(text, "\n", asked->book, asked->row);
}

static bool possible(const run_tools_row_view *asked, uint8_t verb) {
    if (!run_ledger_can(asked->row, verb)) return false;
    return verb != RUN_VERB_PUBLISH || run_ledger_may_publish(asked->book, asked->row);
}

static void say_possible(core_buf_t *text, const run_tools_row_view *asked) {
    bool some = false;
    run_tools_put(text, "\npossible now: ");
    for (size_t index = 0; index < sizeof verb_words / sizeof verb_words[0]; index++) {
        if (!possible(asked, verb_words[index].verb)) continue;
        if (some) run_tools_put(text, ", ");
        run_tools_put(text, verb_words[index].word);
        some = true;
    }
    if (!some) run_tools_put(text, "nothing");
    if (run_tools_working(asked->row)) run_tools_put(text, "\nstill working: ask again in about 30 s");
}

static uint32_t say_file_rows(core_buf_t *text, core_str_t rows) {
    size_t from = 0;
    uint32_t count = 0;
    while (from < rows.len) {
        const char *end = memchr(rows.ptr + from, '\n', rows.len - from);
        size_t length = end == NULL ? rows.len - from : (size_t)(end - rows.ptr) - from;
        run_tools_put(text, "\n");
        hide_put_line(text, (core_str_t){.ptr = rows.ptr + from, .len = length});
        from += length + 1u;
        count++;
    }
    return count;
}

static void say_files(core_buf_t *text, const run_tools_row_view *asked) {
    const run_tools_patch *patch = asked->patch;
    uint32_t files = asked->row->files;
    uint32_t shown;
    if (files == 0u) return;
    if (patch == NULL || patch->run_id != asked->row->run_id || patch->bytes > sizeof patch->rows) {
        run_tools_put(text, "\nchanged files: kept for the newest result only");
        return;
    }
    run_tools_put(text, "\nchanged files (A added, M modified, D deleted; lines added, lines removed, path):");
    shown = say_file_rows(text, (core_str_t){.ptr = patch->rows, .len = patch->bytes});
    if (files > shown) run_tools_put_number(text, "\n(", (uint64_t)files - shown, " more files not shown)");
}

static void say_marked(core_buf_t *text, const run_screen_guard *guard) {
    uint32_t shown;
    if (guard->files == 0u) {
        run_tools_put(text, guard->unread_files == 0u ? "\nprotected files: none" : "\nprotected files: none among the names that were compared");
    } else {
        run_tools_put(text, "\nprotected files (owner: the owner must agree; readers: two readers, and the owner when one gets looser):");
        shown = say_file_rows(text, (core_str_t){.ptr = guard->text, .len = guard->bytes});
        if (guard->files > shown) run_tools_put_number(text, "\n(", (uint64_t)guard->files - shown, " more protected files not shown)");
    }
    if (guard->unread_files > 0u) run_tools_put_number(text, "\nnot compared, look yourself: ", guard->unread_files, " files with long names");
}

static void say_protected(core_buf_t *text, const run_tools_row_view *asked) {
    const run_screen_guard *guard = asked->screen == NULL ? NULL : run_screen_guard_of(asked->screen, asked->row->run_id);
    if (!run_ledger_has_patch(asked->row)) return;
    if (guard != NULL) say_marked(text, guard);
    else run_tools_put(text, "\nprotected files: not known here, look at the names of the changed files");
}

static void say_head(core_buf_t *text, const run_tools_row_view *asked, const run_ledger_row *row) {
    run_tools_put_number(text, "run: ", row->run_id, "\n");
    run_tools_put_number(text, "issue: ", row->issue, "");
    run_tools_put_project(text, "\nproject: ", asked->projects, run_ledger_project(row));
    run_tools_put(text, "\nstate: ");
    say_state(text, row);
}

void run_tools_say_run(core_buf_t *text, const run_tools_row_view *asked) {
    const run_ledger_row *row = asked->row;
    if (row == NULL) {
        run_tools_put(text, "no such run");
        return;
    }
    say_head(text, asked, row);
    say_unfinished(text, row);
    say_chain(text, asked);
    say_life(text, row, asked->now_us);
    say_cost(text, row);
    say_result(text, row);
    say_answers(text, row);
    say_words(text, row);
    say_pull(text, row);
    say_possible(text, asked);
    say_files(text, asked);
    say_protected(text, asked);
}
