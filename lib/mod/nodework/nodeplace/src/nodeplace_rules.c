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

static const nodeplace_way ways[] = {
    [NODEPLACE_FIRST_FIT] = {.rule = nodeplace_first_fit},
    [NODEPLACE_LEAST_LOADED] = {.rule = nodeplace_least_loaded, .before = nodeplace_least_before, .fits = nodeplace_least_fits},
};

const nodeplace_way *nodeplace_way_of(uint32_t number) {
    return number < sizeof ways / sizeof ways[0] && ways[number].rule != NULL ? &ways[number] : NULL;
}
