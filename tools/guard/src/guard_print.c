#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/ds/judgechange/judgechange.h"
#include "tools/guard/guard.h"

typedef struct guard_need {
    judgechange_lack lack;
    const char *text;
} guard_need;

static const core_str_t line_end = {"\n", 1};

static const char *const who[] = {
    [GUARDFILES_ASK_NOBODY] = "nobody",
    [GUARDFILES_ASK_TWO_READERS] = "two readers",
    [GUARDFILES_ASK_OWNER] = "the owner",
    [GUARDFILES_ASK_JUDGECHANGE] = "the judge alone",
};

static const char *const answers[] = {
    [GUARDFILES_NOT_PROTECTED] = "not protected",
    [GUARDFILES_EQUAL] = "neither looser nor stricter",
    [GUARDFILES_STRICTER] = "stricter",
    [GUARDFILES_LOOSER] = "looser: it lets more through or asks for less",
    [GUARDFILES_NOT_KNOWN] = "not known: no program can compare this change",
    [GUARDFILES_JUDGE] = "it belongs to the judge",
};

static const char *const whys[GUARD_WHYS] = {
    [GUARD_WHY_NO_LIST] = "not known: before the change there is no good tools/guard/files.tsv",
    [GUARD_WHY_GONE] = "looser: the file is gone",
    [GUARD_WHY_NOT_PLAIN] = "not known: a link, a folder or something else that is no plain file",
    [GUARD_WHY_TOO_LARGE] = "not known: larger than 1 MiB",
};

static const char *const faults[GUARD_FAULTS] = {
    [GUARD_NO_FAULT] = "",
    [GUARD_NO_PATHS] = "the list of changed paths is empty",
    [GUARD_PATHS_CUT] = "the list of changed paths does not end with a line end",
    [GUARD_TOO_MANY_PATHS] = "more than 16384 changed paths",
    [GUARD_LIST_NOT_READ] = "the list of protected files cannot be read",
    [GUARD_FILE_NOT_READ] = "a changed file cannot be read, changed path number ",
    [GUARD_IN_NEITHER] = "neither folder has the changed path number ",
};

static const guard_need needs[] = {
    {JUDGECHANGE_OTHER_FILES, "take the files that do not belong to the judge into a change of their own"},
    {JUDGECHANGE_ASK_OLD, "the old judge must be green on the changed tree"},
    {JUDGECHANGE_ASK_NEW, "the new judge must be green on the present main with this change"},
};

static void put_path(core_buf_t *line, core_str_t path) {
    for (size_t index = 0; index < path.len; index++) {
        const char byte = path.ptr[index];
        core_buf_put_char(line, byte < ' ' || byte > '~' ? '?' : byte);
    }
}

static bool send(const core_buf_t *line, const guard_sink *sink) {
    return !core_buf_overflow(line) && sink->line(sink->context, core_buf_str(line));
}

static bool print_file(guard_work *work, core_str_t path, const guard_found *found, const guard_sink *sink) {
    core_buf_t line;
    const char *reason = found->why == GUARD_WHY_ANSWER ? answers[found->answer] : whys[found->why];
    (void)core_buf_init(&line, work->line, sizeof work->line);
    core_buf_put_str(&line, core_str_from_cstr(who[guardfiles_asks(found->answer)]));
    core_buf_put_char(&line, '\t');
    put_path(&line, path);
    core_buf_put_char(&line, '\t');
    core_buf_put_str(&line, core_str_from_cstr(reason));
    return send(&line, sink);
}

static bool print_files(guard_work *work, core_str_t rest, guardfiles_answer answer, const guard_sink *sink) {
    core_str_t path;
    for (uint32_t index = 0; core_str_split_once(rest, line_end, &path, &rest); index++) {
        const guard_found *found = &work->found[index];
        if (found->answer == answer && !print_file(work, path, found, sink)) return false;
    }
    return true;
}

static uint32_t count_of(const guard_work *work, uint32_t count, guardfiles_answer answer) {
    uint32_t times = 0;
    for (uint32_t index = 0; index < count; index++) times += work->found[index].answer == answer ? 1U : 0U;
    return times;
}

__attribute__((noinline)) static bool print_needs(guard_work *work, uint32_t other_files, const guard_sink *sink) {
    const judgechange_question question = {.before = {.gate = {{1}}, .toolchain = {{1}}, .policy = {{1}}, .image = {{1}}},
                                           .after = {.gate = {{2}}, .toolchain = {{1}}, .policy = {{1}}, .image = {{1}}},
                                           .changed_tree = {{1}},
                                           .merged_tree = {{1}},
                                           .other_files = other_files};
    const uint32_t missing = judgechange_look(&question).missing;
    for (size_t index = 0; index < sizeof needs / sizeof needs[0]; index++) {
        core_buf_t line;
        if ((missing & needs[index].lack) == 0) continue;
        (void)core_buf_init(&line, work->line, sizeof work->line);
        core_buf_put_str(&line, core_str_from_cstr("needed\t"));
        core_buf_put_str(&line, core_str_from_cstr(needs[index].text));
        if (!send(&line, sink)) return false;
    }
    return true;
}

static bool print_sum(guard_work *work, const guard_result *result, const guard_sink *sink) {
    core_buf_t line;
    (void)core_buf_init(&line, work->line, sizeof work->line);
    core_buf_put_str(&line, core_str_from_cstr("answer\t"));
    core_buf_put_str(&line, core_str_from_cstr(who[guardfiles_asks(result->worst)]));
    core_buf_put_char(&line, '\t');
    core_buf_put_u64(&line, result->count - count_of(work, result->count, GUARDFILES_NOT_PROTECTED));
    core_buf_put_str(&line, core_str_from_cstr(" protected of "));
    core_buf_put_u64(&line, result->count);
    core_buf_put_str(&line, core_str_from_cstr(" changed"));
    return send(&line, sink);
}

static bool print_fault(guard_work *work, const guard_result *result, const guard_sink *sink) {
    core_buf_t line;
    (void)core_buf_init(&line, work->line, sizeof work->line);
    core_buf_put_str(&line, core_str_from_cstr("guard: "));
    core_buf_put_str(&line, core_str_from_cstr(faults[result->fault]));
    if (result->fault == GUARD_FILE_NOT_READ || result->fault == GUARD_IN_NEITHER) core_buf_put_u64(&line, result->count);
    core_buf_put_str(&line, core_str_from_cstr("; no answer, so the owner must agree"));
    return send(&line, sink);
}

bool guard_print(guard_work *work, const guard_change *change, const guard_result *result, const guard_sinks *sinks) {
    if (result->fault != GUARD_NO_FAULT) return print_fault(work, result, &sinks->err);
    for (uint32_t back = 0; back <= GUARDFILES_JUDGE; back++) {
        if (!print_files(work, change->paths, GUARDFILES_JUDGE - back, &sinks->out)) return false;
    }
    if (result->worst == GUARDFILES_JUDGE
        && !print_needs(work, result->count - count_of(work, result->count, GUARDFILES_JUDGE), &sinks->out)) {
        return false;
    }
    return print_sum(work, result, &sinks->out);
}
