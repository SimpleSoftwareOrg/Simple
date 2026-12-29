#include "lib/view/screenweight/screenweight.h"

typedef struct deep_stop {
    const json_value_t *value;
    size_t next;
} deep_stop;

static bool deep_holds(const json_value_t *value) {
    return json_type(value) == JSON_OBJECT || json_type(value) == JSON_ARRAY;
}

bool screenweight_deep(const json_value_t *part) {
    deep_stop stops[SCREENWEIGHT_DEPTH_MAX] = {{.value = part}};
    uint32_t depth = 1;
    while (depth > 0) {
        deep_stop *stop = &stops[depth - 1];
        if (stop->next == json_len(stop->value)) {
            depth--;
            continue;
        }
        const json_value_t *child = json_at(stop->value, stop->next);
        stop->next++;
        if (!deep_holds(child)) continue;
        if (depth == SCREENWEIGHT_DEPTH_MAX) return true;
        stops[depth] = (deep_stop){.value = child};
        depth++;
    }
    return false;
}
