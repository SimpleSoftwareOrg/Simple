#include <stddef.h>
#include <stdint.h>

#include "lib/mod/nodework/nodeplace/src/nodeplace_internal.h"

nodeplace_answer nodeplace_first_fit(const nodeplace_question *question) {
    nodeplace_answer answer = {.reason = NODEPLACE_NO_OPEN_NODE};
    for (uint16_t number = 0; number < question->node_count; number++) {
        const nodeplace_node *node = &question->nodes[number];
        if (nodeplace_fits(node, &question->demand)) {
            return (nodeplace_answer){.node = number, .reason = NODEPLACE_CHOSEN};
        }
        if (node->open) answer.reason = NODEPLACE_NO_ROOM;
    }
    return answer;
}

static const nodeplace_rule rules[] = {[NODEPLACE_FIRST_FIT] = nodeplace_first_fit};

nodeplace_rule nodeplace_rule_of(uint32_t number) {
    return number < sizeof rules / sizeof rules[0] ? rules[number] : NULL;
}
