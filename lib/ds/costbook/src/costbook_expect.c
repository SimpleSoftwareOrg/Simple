#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/costbook/costbook.h"
#include "lib/ds/costbook/src/costbook_internal.h"

enum { MEDIAN_HALVES = 2 };

typedef struct costbook_choice {
    uint32_t value;
    costbook_from from;
} costbook_choice;

typedef struct costbook_ladder {
    const uint32_t *kind;
    const uint32_t *job_class;
    uint32_t first;
} costbook_ladder;

typedef struct costbook_room {
    uint32_t stopped_at_kib;
    uint32_t largest_kib;
} costbook_room;

static const costbook_row no_row;

static const costbook_row *row_or_none(const costbook_row *rows, uint32_t capacity, costbook_key key) {
    const costbook_row *row = costbook_find(rows, capacity, key);
    return row == NULL ? &no_row : row;
}

static uint32_t sorted_into(const uint32_t *values, uint32_t *sorted) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < COSTBOOK_VALUES; index++) {
        uint32_t place = count;
        if (values[index] == 0) continue;
        for (; place > 0 && sorted[place - 1u] > values[index]; place--) sorted[place] = sorted[place - 1u];
        sorted[place] = values[index];
        count++;
    }
    return count;
}

static uint32_t median_of(const uint32_t *values) {
    uint32_t sorted[COSTBOOK_VALUES];
    uint32_t count = sorted_into(values, sorted);
    return count == 0 ? DEMAND_UNKNOWN : sorted[(count - 1u) / MEDIAN_HALVES] - 1u;
}

static costbook_choice first_value(uint32_t first) {
    return (costbook_choice){first, first == DEMAND_UNKNOWN ? COSTBOOK_FROM_NOTHING : COSTBOOK_FROM_FIRST};
}

static costbook_choice expected_of(const costbook_ladder *ladder) {
    uint32_t kind = median_of(ladder->kind);
    uint32_t job_class = median_of(ladder->job_class);
    if (kind != DEMAND_UNKNOWN) return (costbook_choice){kind, COSTBOOK_FROM_KIND};
    if (job_class != DEMAND_UNKNOWN) return (costbook_choice){job_class, COSTBOOK_FROM_CLASS};
    return first_value(ladder->first);
}

static costbook_choice highest_of(const costbook_ladder *ladder) {
    uint32_t kind[COSTBOOK_VALUES];
    uint32_t job_class[COSTBOOK_VALUES];
    uint32_t kinds = sorted_into(ladder->kind, kind);
    uint32_t classes = sorted_into(ladder->job_class, job_class);
    if (kinds == 0 && classes == 0) return first_value(ladder->first);
    if (kinds >= COSTBOOK_ENOUGH || classes == 0 || (kinds > 0 && kind[kinds - 1u] >= job_class[classes - 1u])) {
        return (costbook_choice){kind[kinds - 1u] - 1u, COSTBOOK_FROM_KIND};
    }
    return (costbook_choice){job_class[classes - 1u] - 1u, COSTBOOK_FROM_CLASS};
}

static uint32_t sum(uint32_t left, uint32_t right) {
    return left > DEMAND_LARGEST - right ? DEMAND_LARGEST : left + right;
}

static bool was_stopped(const costbook_room *room) {
    return room->stopped_at_kib != 0 && room->stopped_at_kib != DEMAND_UNKNOWN;
}

static bool may_fit(uint32_t highest, const costbook_room *room) {
    if (was_stopped(room) && room->stopped_at_kib >= room->largest_kib) return false;
    return highest == DEMAND_UNKNOWN || highest <= room->largest_kib;
}

static costbook_choice safe_of(const costbook_ladder *ladder, const costbook_room *room) {
    costbook_choice safe = highest_of(ladder);
    bool fits = may_fit(safe.value, room);
    uint32_t twice = was_stopped(room) ? sum(room->stopped_at_kib, room->stopped_at_kib) : 0;
    if (safe.from == COSTBOOK_FROM_KIND || safe.from == COSTBOOK_FROM_CLASS) safe.value = sum(safe.value, COSTBOOK_MARGIN_KIB);
    if (twice != 0 && (safe.value == DEMAND_UNKNOWN || twice > safe.value)) safe = (costbook_choice){twice, COSTBOOK_FROM_STOP};
    if (fits && safe.value != DEMAND_UNKNOWN && safe.value > room->largest_kib) safe.value = room->largest_kib;
    return safe;
}

costbook_source costbook_expect(const costbook_row *rows, uint32_t capacity, const costbook_question *question, demand *answer) {
    const costbook_row *kind = row_or_none(rows, capacity, (costbook_key){question->kind, COSTBOOK_KIND_ROW});
    const costbook_row *job_class = row_or_none(rows, capacity, (costbook_key){question->job_class, COSTBOOK_CLASS_ROW});
    costbook_room rooms[] = {{question->stopped_at_memory_kib, question->largest_memory_kib},
                             {question->stopped_at_space_kib, question->largest_space_kib}};
    costbook_figures figures = costbook_figures_of(&question->first);
    costbook_source source;
    for (uint32_t index = 0; index < COSTBOOK_ANSWERS; index++) {
        bool expected = index < COSTBOOK_FIGURES;
        uint32_t figure = expected ? index : index - COSTBOOK_SAFE_MEMORY + COSTBOOK_MEMORY;
        costbook_ladder ladder = {kind->values[figure], job_class->values[figure], figures.of[index]};
        costbook_choice choice = expected ? expected_of(&ladder) : safe_of(&ladder, &rooms[index - COSTBOOK_SAFE_MEMORY]);
        figures.of[index] = choice.value;
        source.of[index] = choice.from;
    }
    memcpy(answer, &figures, sizeof *answer);
    return source;
}
