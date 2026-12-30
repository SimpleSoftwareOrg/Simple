#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "systems/factory_work/run/brief/brief.h"
#include "systems/factory_work/run/brief/src/brief_text.h"

const char brief_rules_tree[] = "4b825dc642cb6eb9a060e54bf8d69288fbee4904";

static const char rules_mark[] = "tree 4b825dc642cb6eb9a060e54bf8d69288fbee4904\n\n";

static size_t mark_at(const char *bytes, size_t len) {
    size_t mark = sizeof rules_mark - 1u;
    for (size_t spot = len < mark ? 0u : len - mark + 1u; spot > 0u; spot--) {
        if (memcmp(bytes + spot - 1u, rules_mark, mark) == 0) return spot - 1u;
    }
    return len;
}

bool brief_rules_read(const char *bytes, size_t len, brief_rules *rules) {
    size_t spot = mark_at(bytes, len);
    *rules = (brief_rules){.agents = bytes, .agents_len = spot};
    if (spot == len) return true;
    rules->checks = bytes + spot + sizeof rules_mark - 1u;
    rules->checks_len = len - spot - (sizeof rules_mark - 1u);
    return brief_trimmed(rules->checks, rules->checks_len) > 0u;
}
