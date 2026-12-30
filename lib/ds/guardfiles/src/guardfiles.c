#include "lib/ds/guardfiles/guardfiles.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/guardfiles/src/guardfiles_internal.h"

static const guardfiles_rule list_rule = {.way = GUARDFILES_LINES_SHUT};

static guardfiles_answer worse(guardfiles_answer left, guardfiles_answer right) {
    return left > right ? left : right;
}

static const guardfiles_change *change_of_list(const guardfiles_input *input) {
    for (uint32_t index = 0; index < input->change_count; index++) {
        if (core_str_eq(input->changes[index].path, input->list_path)) return &input->changes[index];
    }
    return NULL;
}

static bool readable(const guardfiles_file *file) {
    if (!file->there) return true;
    return file->size <= GUARDFILES_FILE_BYTES && guardfiles_is_text(file->bytes, file->size);
}

static void begin(guardfiles_side *side, const guardfiles_file *file) {
    side->bytes = file->bytes;
    side->size = file->there ? file->size : 0;
    side->row_count = 0;
    side->table_count = 0;
    side->broken = false;
}

static guardfiles_answer compare_bytes(guardfiles_space *space, const guardfiles_rule *rule, const guardfiles_change *change) {
    begin(&space->before, &change->before);
    begin(&space->after, &change->after);
    return guardfiles_compare(space, rule);
}

static guardfiles_answer judge_by(guardfiles_space *space, const guardfiles_rule *rule, const guardfiles_change *change) {
    if (rule->way == GUARDFILES_JUDGE_ITSELF) return GUARDFILES_JUDGE;
    if (!change->after.there) return change->before.there ? GUARDFILES_LOOSER : GUARDFILES_NOT_KNOWN;
    if (rule->way == GUARDFILES_SEALED) return GUARDFILES_NOT_KNOWN;
    if (!readable(&change->before) || !readable(&change->after)) return GUARDFILES_NOT_KNOWN;
    return rule->way == GUARDFILES_WATCHED ? GUARDFILES_STRICTER : compare_bytes(space, rule, change);
}

static guardfiles_answer judge_one(guardfiles_space *space, core_str_t list_path, const guardfiles_change *change) {
    guardfiles_answer answer = GUARDFILES_NOT_PROTECTED;
    if (!guardfiles_clean_path(change->path)) return GUARDFILES_NOT_KNOWN;
    if (core_str_eq(change->path, list_path)) answer = judge_by(space, &list_rule, change);
    for (uint32_t index = 0; index < space->rule_count; index++) {
        const guardfiles_rule *rule = &space->rules[index];
        if (guardfiles_covers(rule->path, change->path)) answer = worse(answer, judge_by(space, rule, change));
    }
    return answer;
}

static bool learn_list(guardfiles_space *space, const guardfiles_input *input) {
    const guardfiles_change *change = change_of_list(input);
    const guardfiles_file *list = change == NULL ? &input->list : &change->before;
    if (!guardfiles_clean_path(input->list_path) || !readable(list)) return false;
    return list->there && guardfiles_read_list(space, list);
}

static void judge_all(guardfiles_space *space, const guardfiles_input *input, bool known, guardfiles_answer *answers) {
    for (uint32_t index = 0; index < input->change_count; index++) {
        answers[index] = known ? judge_one(space, input->list_path, &input->changes[index]) : GUARDFILES_NOT_KNOWN;
    }
}

void guardfiles_judge_each(guardfiles_space *space, const guardfiles_input *input, guardfiles_answer *answers) {
    judge_all(space, input, learn_list(space, input), answers);
}

guardfiles_answer guardfiles_judge(guardfiles_space *space, const guardfiles_input *input, guardfiles_answer *answers) {
    bool known = learn_list(space, input);
    guardfiles_answer worst = known ? GUARDFILES_NOT_PROTECTED : GUARDFILES_NOT_KNOWN;
    judge_all(space, input, known, answers);
    for (uint32_t index = 0; index < input->change_count; index++) worst = worse(worst, answers[index]);
    return worst;
}

guardfiles_ask guardfiles_asks(guardfiles_answer answer) {
    switch (answer) {
        case GUARDFILES_NOT_PROTECTED: return GUARDFILES_ASK_NOBODY;
        case GUARDFILES_EQUAL:
        case GUARDFILES_STRICTER: return GUARDFILES_ASK_TWO_READERS;
        case GUARDFILES_JUDGE: return GUARDFILES_ASK_JUDGECHANGE;
        case GUARDFILES_LOOSER:
        case GUARDFILES_NOT_KNOWN:
        default: return GUARDFILES_ASK_OWNER;
    }
}
