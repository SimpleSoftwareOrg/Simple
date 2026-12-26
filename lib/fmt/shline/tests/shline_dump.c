#include "lib/fmt/shline/tests/shline_dump.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { DUMP_DEEP = 40 };

typedef struct dump_stack {
    uint16_t nodes[DUMP_DEEP];
    size_t deep;
} dump_stack;

static const char *const dump_opens[] = {
    [SHLINE_LIST] = "(", [SHLINE_PIPE] = "pipe(", [SHLINE_COMMAND] = "run(", [SHLINE_GROUP] = "group(", [SHLINE_FOR] = "for(",
    [SHLINE_IF] = "if(", [SHLINE_ASSIGN] = "", [SHLINE_WORD] = "", [SHLINE_REDIRECT] = "", [SHLINE_BODY] = " body(", [SHLINE_TEXT] = "'",
    [SHLINE_VARIABLE] = "$", [SHLINE_STATUS] = "$?", [SHLINE_STAR] = "*", [SHLINE_QUESTION] = "?", [SHLINE_CLASS] = "[", [SHLINE_BRACE] = "{",
    [SHLINE_CHOICE] = "<",
};

static const char *const dump_closes[] = {
    [SHLINE_LIST] = ")", [SHLINE_PIPE] = ")", [SHLINE_COMMAND] = ")", [SHLINE_GROUP] = ")", [SHLINE_FOR] = ")", [SHLINE_IF] = ")",
    [SHLINE_ASSIGN] = "", [SHLINE_WORD] = "", [SHLINE_REDIRECT] = "", [SHLINE_BODY] = ")", [SHLINE_TEXT] = "'", [SHLINE_VARIABLE] = "",
    [SHLINE_STATUS] = "", [SHLINE_STAR] = "", [SHLINE_QUESTION] = "", [SHLINE_CLASS] = "]", [SHLINE_BRACE] = "}", [SHLINE_CHOICE] = ">",
};

static const char *const dump_flows[] = {
    [SHLINE_NO_FLOW] = "", [SHLINE_INPUT] = "<", [SHLINE_OUTPUT] = ">", [SHLINE_APPEND] = ">>", [SHLINE_COPY] = ">&", [SHLINE_HERE] = "<<@",
};

static const char *const dump_joins[] = {[SHLINE_ALWAYS] = "", [SHLINE_AND] = "and ", [SHLINE_OR] = "or "};

static void dump_put(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

static void dump_redirect(core_buf_t *into, const shline_node *node) {
    core_buf_put_u64(into, node->channel);
    dump_put(into, dump_flows[node->flow]);
    if (node->flow == SHLINE_COPY) {
        core_buf_put_u64(into, node->source);
    }
    if (node->flow == SHLINE_HERE) {
        core_buf_put_u64(into, node->body);
    }
}

static void dump_open(core_buf_t *into, const shline *line, uint16_t place) {
    const shline_node *node = &line->nodes[place];
    dump_put(into, dump_joins[node->join]);
    dump_put(into, node->negated ? "not " : "");
    dump_put(into, node->quoted ? "\"" : "");
    dump_put(into, dump_opens[node->kind]);
    core_buf_put_str(into, shline_text(line, place));
    dump_put(into, node->kind == SHLINE_ASSIGN ? "=" : "");
    if (node->kind == SHLINE_REDIRECT) {
        dump_redirect(into, node);
    }
}

static void dump_gap(core_buf_t *into, const shline *line, const dump_stack *stack, uint16_t place) {
    uint16_t parent;
    if (stack->deep == 0u) {
        return;
    }
    parent = stack->nodes[stack->deep - 1u];
    if (line->nodes[parent].kind <= SHLINE_IF && (parent + 1u != place || line->nodes[parent].kind == SHLINE_FOR)) {
        dump_put(into, " ");
    }
}

static void dump_ends(core_buf_t *into, const shline *line, dump_stack *stack, uint16_t place) {
    while (stack->deep > 0u && line->nodes[stack->nodes[stack->deep - 1u]].end <= place) {
        stack->deep--;
        dump_put(into, dump_closes[line->nodes[stack->nodes[stack->deep]].kind]);
    }
}

void shline_dump(core_buf_t *into, const shline *line) {
    dump_stack stack = {.deep = 0};
    for (uint16_t place = 0; place < line->count && stack.deep < DUMP_DEEP; place++) {
        dump_ends(into, line, &stack, place);
        dump_gap(into, line, &stack, place);
        dump_open(into, line, place);
        stack.nodes[stack.deep] = place;
        stack.deep++;
    }
    dump_ends(into, line, &stack, line->count);
}

static bool dump_text_whole(const shline *line, const shline_node *node) {
    return node->text <= line->used && node->length <= line->used - node->text && node->kind <= SHLINE_CHOICE;
}

static bool dump_node_whole(const shline *line, uint16_t place, uint16_t limit) {
    const shline_node *node = &line->nodes[place];
    bool holds = dump_text_whole(line, node);
    if (node->flow == SHLINE_HERE) {
        return holds && node->body > place && node->body < line->count && line->nodes[node->body].kind == SHLINE_BODY;
    }
    return holds && node->body == 0u && node->end > place && node->end <= limit && node->place <= SHLINE_BYTES;
}

bool shline_dump_whole(const shline *line) {
    dump_stack stack = {.deep = 0};
    for (uint16_t place = 0; place < line->count; place++) {
        uint16_t limit = line->count;
        while (stack.deep > 0u && line->nodes[stack.nodes[stack.deep - 1u]].end <= place) {
            stack.deep--;
        }
        if (stack.deep > 0u) {
            limit = line->nodes[stack.nodes[stack.deep - 1u]].end;
        }
        if (stack.deep == DUMP_DEEP || !dump_node_whole(line, place, limit)) {
            return false;
        }
        stack.nodes[stack.deep] = place;
        stack.deep++;
    }
    return line->count > 0u && line->count <= SHLINE_NODES && line->used <= SHLINE_BYTES;
}

bool shline_dump_empty(const shline *line) {
    static const shline_node zero;
    uint32_t used = 0;
    for (size_t place = 0; place < SHLINE_NODES; place++) {
        used += memcmp(&line->nodes[place], &zero, sizeof zero) != 0 ? 1u : 0u;
    }
    for (size_t place = 0; place < SHLINE_BYTES; place++) {
        used += line->text[place] != '\0' ? 1u : 0u;
    }
    return used == 0u && line->count == 0u && line->used == 0u;
}
