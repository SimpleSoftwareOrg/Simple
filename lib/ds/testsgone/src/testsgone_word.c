#include "lib/ds/testsgone/src/testsgone_internal.h"

static testsgone_reason judge_names(const testsgone_change *change, const testsgone_word *word) {
    uint32_t most = word->kind == TESTSGONE_MOVED ? 1 : TESTSGONE_NAMES;
    if (word->names.count == 0 || word->names.count > most) return TESTSGONE_WRONG_COUNT;
    for (uint32_t index = 0; index < word->names.count; index++) {
        const testsgone_test *name = &word->names.tests[index];
        if (!testsgone_holds(&change->after, name)) return TESTSGONE_NEW_MISSING;
        if (word->kind == TESTSGONE_MOVED && testsgone_holds(&change->before, name)) return TESTSGONE_NEW_IS_OLD;
    }
    return TESTSGONE_EXPLAINED;
}

static testsgone_reason judge_folder(const testsgone_change *change, const testsgone_word *word) {
    if (!testsgone_in_folder(word->test.target, word->folder)) return TESTSGONE_OTHER_FOLDER;
    if (!word->folder_is_gone || testsgone_has_folder(&change->after, word->folder)) return TESTSGONE_FOLDER_STANDS;
    return TESTSGONE_EXPLAINED;
}

static testsgone_reason judge_kind(const testsgone_change *change, const testsgone_word *word) {
    if (word->kind == TESTSGONE_MOVED || word->kind == TESTSGONE_REPLACED) return judge_names(change, word);
    return word->kind == TESTSGONE_GONE ? judge_folder(change, word) : TESTSGONE_UNKNOWN_KIND;
}

testsgone_reason testsgone_judge(const testsgone_change *change, const testsgone_word *word) {
    testsgone_reason reason = judge_kind(change, word);
    if (reason != TESTSGONE_EXPLAINED) return reason;
    if (!word->reader_agrees) return TESTSGONE_NOT_AGREED;
    if (word->reader_model == 0 || change->writer_model == 0) return TESTSGONE_MODEL_UNKNOWN;
    if (word->reader_model == change->writer_model) return TESTSGONE_SAME_MODEL;
    return TESTSGONE_EXPLAINED;
}
