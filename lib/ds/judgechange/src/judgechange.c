#include "lib/ds/judgechange/judgechange.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

static bool is_known(const judgechange_digest *digest) {
    static const judgechange_digest zeros = {{0}};
    return memcmp(digest->bytes, zeros.bytes, sizeof zeros.bytes) != 0;
}

static bool is_known_judge(const judgechange_judge *judge) {
    return is_known(&judge->gate) && is_known(&judge->toolchain) && is_known(&judge->policy) && is_known(&judge->image);
}

static bool is_same(const judgechange_digest *left, const judgechange_digest *right) {
    return memcmp(left->bytes, right->bytes, sizeof left->bytes) == 0;
}

static uint32_t bit_of(const judgechange_digest *before, const judgechange_digest *after, judgechange_part part) {
    bool stays = is_known(before) && is_known(after) && is_same(before, after);
    return stays ? 0u : (uint32_t)part;
}

static bool is_verdict(const judgechange_verdict *verdict) {
    if (verdict->said != JUDGECHANGE_GREEN && verdict->said != JUDGECHANGE_RED) return false;
    return verdict->required != 0 && verdict->seen >= verdict->required;
}

static judgechange_said word_of(const judgechange_question *question, const judgechange_judge *judge, const judgechange_digest *tree) {
    judgechange_said word = JUDGECHANGE_NO_WORD;
    for (uint32_t index = 0; index < question->verdict_count; index++) {
        const judgechange_verdict *verdict = &question->verdicts[index];
        if (!is_verdict(verdict) || !is_same(&verdict->tree, tree)) continue;
        if (judgechange_changed(&verdict->judge, judge) != 0) continue;
        if (verdict->said == JUDGECHANGE_RED) return JUDGECHANGE_RED;
        word = JUDGECHANGE_GREEN;
    }
    return word;
}

static uint32_t lack_of(judgechange_said word, judgechange_lack ask, judgechange_lack is_red) {
    if (word == JUDGECHANGE_NO_WORD) return (uint32_t)ask;
    return word == JUDGECHANGE_RED ? (uint32_t)is_red : 0u;
}

static uint32_t missing_of(const judgechange_question *question) {
    judgechange_said old_word = word_of(question, &question->before, &question->changed_tree);
    judgechange_said new_word = word_of(question, &question->after, &question->merged_tree);
    uint32_t missing = question->other_files != 0 ? (uint32_t)JUDGECHANGE_OTHER_FILES : 0u;
    missing |= lack_of(old_word, JUDGECHANGE_ASK_OLD, JUDGECHANGE_OLD_IS_RED);
    missing |= lack_of(new_word, JUDGECHANGE_ASK_NEW, JUDGECHANGE_NEW_IS_RED);
    return missing;
}

uint32_t judgechange_changed(const judgechange_judge *before, const judgechange_judge *after) {
    uint32_t changed = bit_of(&before->gate, &after->gate, JUDGECHANGE_GATE);
    changed |= bit_of(&before->toolchain, &after->toolchain, JUDGECHANGE_TOOLCHAIN);
    changed |= bit_of(&before->policy, &after->policy, JUDGECHANGE_POLICY);
    changed |= bit_of(&before->image, &after->image, JUDGECHANGE_IMAGE);
    return changed;
}

judgechange_answer judgechange_look(const judgechange_question *question) {
    judgechange_answer answer = {.state = JUDGECHANGE_NO_QUESTION, .changed = judgechange_changed(&question->before, &question->after)};
    if (!is_known_judge(&question->before) || !is_known_judge(&question->after)) return answer;
    if (answer.changed == 0) {
        answer.state = JUDGECHANGE_NO_CHANGE;
        return answer;
    }
    if (!is_known(&question->changed_tree) || !is_known(&question->merged_tree)) return answer;
    if (question->verdict_count > JUDGECHANGE_VERDICTS) return answer;
    answer.missing = missing_of(question);
    answer.state = answer.missing == 0 ? JUDGECHANGE_LANDS : JUDGECHANGE_MISSING;
    return answer;
}
