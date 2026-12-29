#include "lib/ds/judgechange/tests/judgechange_kit.h"

#include <stdint.h>
#include <string.h>

enum { CHANGED_TREE = 31, MERGED_TREE = 32, OLD_CHECKS = 40, NEW_CHECKS = 41 };

judgechange_digest judgechange_kit_digest(uint8_t number) {
    judgechange_digest digest = {{0}};
    digest.bytes[JUDGECHANGE_DIGEST_BYTES - 1] = number;
    return digest;
}

judgechange_judge judgechange_kit_judge(uint8_t gate, uint8_t toolchain, uint8_t policy, uint8_t image) {
    judgechange_judge judge = {.gate = judgechange_kit_digest(gate), .toolchain = judgechange_kit_digest(toolchain)};
    judge.policy = judgechange_kit_digest(policy);
    judge.image = judgechange_kit_digest(image);
    return judge;
}

judgechange_digest *judgechange_kit_part(judgechange_judge *judge, uint32_t part) {
    judgechange_digest *const parts[JUDGECHANGE_KIT_PARTS] = {&judge->gate, &judge->toolchain, &judge->policy, &judge->image};
    return parts[part];
}

void judgechange_kit_begin(judgechange_kit *kit) {
    memset(kit, 0, sizeof *kit);
    kit->question.before = judgechange_kit_judge(11, 12, 13, 14);
    kit->question.after = judgechange_kit_judge(21, 12, 13, 14);
    kit->question.changed_tree = judgechange_kit_digest(CHANGED_TREE);
    kit->question.merged_tree = judgechange_kit_digest(MERGED_TREE);
    kit->question.verdicts = kit->verdicts;
}

bool judgechange_kit_begin_both(judgechange_kit *kit) {
    judgechange_kit_begin(kit);
    return judgechange_kit_old(kit) != NULL && judgechange_kit_new(kit) != NULL;
}

static judgechange_verdict *add_green(judgechange_kit *kit, uint32_t checks) {
    judgechange_verdict *verdict = &kit->verdicts[kit->question.verdict_count++];
    verdict->said = JUDGECHANGE_GREEN;
    verdict->required = checks;
    verdict->seen = checks;
    return verdict;
}

judgechange_verdict *judgechange_kit_old(judgechange_kit *kit) {
    judgechange_verdict *verdict = add_green(kit, OLD_CHECKS);
    verdict->tree = kit->question.changed_tree;
    verdict->judge = kit->question.before;
    return verdict;
}

judgechange_verdict *judgechange_kit_new(judgechange_kit *kit) {
    judgechange_verdict *verdict = add_green(kit, NEW_CHECKS);
    verdict->tree = kit->question.merged_tree;
    verdict->judge = kit->question.after;
    return verdict;
}
