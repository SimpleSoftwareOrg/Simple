#include "apps/club/reads/club_reads_book.h"

#include <stddef.h>
#include <string.h>

static const char CASES[] = "cases ";
static const char AUDIT[] = "cases \"action\":\"audit\"";
static const char OWNER[] = "owner";
static const char *const access_verdicts[] = {"Not found: there is no case ", "Not found: there is no profile ", "Not found: there is no know-how article ",
                                              "Refused: you may not do this", "Refused: the know-how base is for staff and owners ",
                                              "Refused: case files are for owners and the people they grant",
                                              "Refused: you are not on the people list ",
                                              "Refused: this service token may not use this action"};

typedef struct compare_run {
    const club_reads_teller *teller;
    club_reads_verdict worst;
} compare_run;

static club_reads_book before_book;
static club_reads_book after_book;
static bool used[CLUB_READS_ROWS];

static const club_reads_verdict verdicts[] = {
    [CLUB_READS_CHANGED] = CLUB_READS_SHOWN,      [CLUB_READS_MORE] = CLUB_READS_ASK,
    [CLUB_READS_NEW] = CLUB_READS_SHOWN,          [CLUB_READS_NEW_IN_CASES] = CLUB_READS_ASK,
    [CLUB_READS_MORE_ELSEWHERE] = CLUB_READS_SHOWN,
    [CLUB_READS_CALL_GONE] = CLUB_READS_ASK,      [CLUB_READS_PERSON_GONE] = CLUB_READS_ASK,
    [CLUB_READS_TAKEN] = CLUB_READS_ASK,
    [CLUB_READS_ERROR] = CLUB_READS_NEVER,        [CLUB_READS_ERASED_CHANGED] = CLUB_READS_NEVER,
    [CLUB_READS_ERASED_GONE] = CLUB_READS_NEVER,  [CLUB_READS_WORD_GONE] = CLUB_READS_NEVER,
    [CLUB_READS_WORD_SEEN] = CLUB_READS_NEVER,    [CLUB_READS_UNREADABLE] = CLUB_READS_BROKEN,
};

static const char *const sayings[] = {
    [CLUB_READS_CHANGED] = "the answer changed and shows no more than before",
    [CLUB_READS_MORE] = "this person sees more than before",
    [CLUB_READS_MORE_ELSEWHERE] = "this person sees something new, outside cases",
    [CLUB_READS_NEW] = "a new answer",
    [CLUB_READS_NEW_IN_CASES] = "a new answer in cases",
    [CLUB_READS_CALL_GONE] = "this call is no longer compared",
    [CLUB_READS_PERSON_GONE] = "this person is no longer compared",
    [CLUB_READS_TAKEN] = "this person may no longer see this",
    [CLUB_READS_ERROR] = "the answer became an error",
    [CLUB_READS_ERASED_CHANGED] = "the answer about the erased profile changed",
    [CLUB_READS_ERASED_GONE] = "nobody asks for the erased profile any more",
    [CLUB_READS_WORD_GONE] = "a text of the erased profile is no longer looked for",
    [CLUB_READS_WORD_SEEN] = "a text of the erased profile is shown",
    [CLUB_READS_UNREADABLE] = "the answer files cannot be read",
};

const char *club_reads_say(club_reads_change change) {
    return change >= CLUB_READS_CHANGED && change <= CLUB_READS_UNREADABLE ? sayings[change] : "unknown";
}

static void tell(compare_run *run, club_reads_finding finding) {
    finding.verdict = verdicts[finding.change];
    if (finding.verdict > run->worst) run->worst = finding.verdict;
    run->teller->tell(run->teller->context, &finding);
}

static void tell_call(compare_run *run, const club_reads_call *call, club_reads_change change, core_str_t row) {
    tell(run, (club_reads_finding){.person = call->person, .call = call->name, .row = row, .change = change});
}

static bool in_cases(const club_reads_call *call) {
    return core_str_starts_with(call->name, core_str_from_cstr(CASES));
}

static bool same_answer(const club_reads_call *before, const club_reads_call *after) {
    if (before->error != after->error || before->count != after->count) return false;
    for (uint32_t index = 0; index < before->count; index++) {
        if (!core_str_eq(before_book.rows[before->first + index], after_book.rows[after->first + index])) return false;
    }
    return true;
}

static bool row_known(const club_reads_call *before, core_str_t row) {
    for (uint32_t index = 0; index < before->count; index++) {
        if (used[index] || !club_reads_row_covers(before_book.rows[before->first + index], row)) continue;
        used[index] = true;
        return true;
    }
    return false;
}

static bool tell_more(compare_run *run, const club_reads_call *before, const club_reads_call *after) {
    bool more = false;
    memset(used, 0, sizeof used);
    for (uint32_t index = 0; index < after->count; index++) {
        core_str_t row = after_book.rows[after->first + index];
        if (!before->error && row_known(before, row)) continue;
        tell_call(run, after, in_cases(after) ? CLUB_READS_MORE : CLUB_READS_MORE_ELSEWHERE, row);
        more = true;
    }
    return more;
}

static bool erased_kept(const club_reads_call *before) {
    for (uint32_t index = 0; index < after_book.call_count; index++) {
        if (after_book.calls[index].erased && core_str_eq(after_book.calls[index].name, before->name)) return true;
    }
    return false;
}

static void judge_missing(compare_run *run, const club_reads_call *before) {
    bool person_gone = !club_reads_has_person(&after_book, before->person);
    club_reads_change change = person_gone ? CLUB_READS_PERSON_GONE : CLUB_READS_CALL_GONE;
    if (before->erased && (!person_gone || !erased_kept(before))) change = CLUB_READS_ERASED_GONE;
    tell_call(run, before, change, (core_str_t){0});
}

static bool access_taken(const club_reads_call *call) {
    core_str_t row = after_book.rows[call->count > 0u ? call->first : 0u];
    if (call->count != 1u) return false;
    for (size_t index = 0; index < sizeof access_verdicts / sizeof access_verdicts[0]; index++) {
        if (core_str_starts_with(row, core_str_from_cstr(access_verdicts[index]))) return true;
    }
    return false;
}

static void judge_difference(compare_run *run, const club_reads_call *before, const club_reads_call *after) {
    core_str_t none = {0};
    if (before->erased) {
        tell_call(run, after, CLUB_READS_ERASED_CHANGED, none);
        return;
    }
    if (after->error && !before->error) {
        tell_call(run, after, access_taken(after) ? CLUB_READS_TAKEN : CLUB_READS_ERROR, none);
        return;
    }
    if (tell_more(run, before, after)) return;
    tell_call(run, after, before->error && in_cases(after) ? CLUB_READS_MORE : CLUB_READS_CHANGED, none);
}

static void judge_call(compare_run *run, const club_reads_call *before) {
    const club_reads_call *after = club_reads_find(&after_book, before);
    if (after == NULL) {
        judge_missing(run, before);
        return;
    }
    if (before->erased != after->erased || !same_answer(before, after)) judge_difference(run, before, after);
}

static void judge_new(compare_run *run) {
    for (uint32_t index = 0; index < after_book.call_count; index++) {
        const club_reads_call *after = &after_book.calls[index];
        bool more = in_cases(after) && !after->error;
        if (club_reads_find(&before_book, after) != NULL) continue;
        tell_call(run, after, more ? CLUB_READS_NEW_IN_CASES : CLUB_READS_NEW, (core_str_t){0});
    }
}

static bool word_kept(const club_reads_word *word) {
    for (uint32_t index = 0; index < after_book.word_count; index++) {
        const club_reads_word *kept = &after_book.words[index];
        if (kept->hidden == word->hidden && core_str_eq(kept->text, word->text)) return true;
    }
    return false;
}

static bool may_hold(const club_reads_call *call, const club_reads_word *word) {
    bool audit = core_str_starts_with(call->name, core_str_from_cstr(AUDIT));
    return word->hidden && (call->erased || (audit && core_str_eq(call->person, core_str_from_cstr(OWNER))));
}

static void seek_word(compare_run *run, const club_reads_word *word) {
    for (uint32_t index = 0; index < after_book.call_count; index++) {
        const club_reads_call *call = &after_book.calls[index];
        for (uint32_t row = 0; row < call->count && !may_hold(call, word); row++) {
            core_str_t text = after_book.rows[call->first + row];
            if (core_str_find(text, word->text) < text.len) tell_call(run, call, CLUB_READS_WORD_SEEN, text);
        }
    }
}

static void judge_words(compare_run *run) {
    for (uint32_t index = 0; index < before_book.word_count; index++) {
        const club_reads_word *word = &before_book.words[index];
        if (word_kept(word)) continue;
        tell(run, (club_reads_finding){.row = word->text, .change = CLUB_READS_WORD_GONE});
        seek_word(run, word);
    }
    for (uint32_t index = 0; index < after_book.word_count; index++) seek_word(run, &after_book.words[index]);
}

club_reads_verdict club_reads_compare(core_str_t before, core_str_t after, const club_reads_teller *teller) {
    compare_run run = {.teller = teller, .worst = CLUB_READS_SAME};
    if (!club_reads_fill(&before_book, before) || !club_reads_fill(&after_book, after)) {
        tell(&run, (club_reads_finding){.change = CLUB_READS_UNREADABLE});
        return run.worst;
    }
    for (uint32_t index = 0; index < before_book.call_count; index++) judge_call(&run, &before_book.calls[index]);
    judge_new(&run);
    judge_words(&run);
    return run.worst;
}
