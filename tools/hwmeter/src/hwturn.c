#include "tools/hwmeter/hwturn.h"

#include <stdint.h>
#include <string.h>

#include "tools/hwmeter/hwparts.h"

enum { HWTURN_MILLE = 1000 };

typedef struct hwturn {
    const hwshot *before;
    const hwshot *after;
    uint32_t span_ms;
} hwturn;

typedef struct hwturn_dimension {
    hwread_value limit;
    hwread_value use;
    hwline_column size;
    hwline_column ours;
    hwline_column others;
    hwline_column free;
} hwturn_dimension;

static const hwturn_dimension hwturn_dimensions[] = {
    {HWREAD_CPU_LIMIT, HWREAD_CPU_US, HWLINE_CPU_SIZE, HWLINE_CPU_OURS, HWLINE_CPU_OTHERS, HWLINE_CPU_FREE},
    {HWREAD_MEM_LIMIT, HWREAD_MEM_USE, HWLINE_MEM_SIZE, HWLINE_MEM_OURS, HWLINE_MEM_OTHERS, HWLINE_MEM_FREE},
    {HWREAD_SWAP_LIMIT, HWREAD_SWAP_USE, HWLINE_SWAP_SIZE, HWLINE_SWAP_OURS, HWLINE_SWAP_OTHERS, HWLINE_SWAP_FREE},
};

static int64_t hwturn_growth(const hwread_group *before, const hwread_group *after, hwread_value value) {
    int64_t first = before->value[value];
    int64_t last = after->value[value];
    uint64_t growth = 0;
    if (first < 0 || last < 0 || !hwparts_grown((uint64_t)first, (uint64_t)last, &growth)) {
        return HWLINE_UNKNOWN;
    }
    return (int64_t)growth;
}

static int64_t hwturn_rate(const hwturn *turn, const hwread_group *before, const hwread_group *after, hwread_value value) {
    int64_t growth = hwturn_growth(before, after, value);
    return growth < 0 ? growth : growth / turn->span_ms;
}

static int64_t hwturn_use(const hwturn *turn, const hwread_group *before, const hwread_group *after, hwread_value value) {
    return value == HWREAD_CPU_US ? hwturn_rate(turn, before, after, value) : after->value[value];
}

static int64_t hwturn_sum(const hwturn *turn, hwread_value value) {
    int64_t sum = 0;
    for (uint32_t index = 0; index < turn->after->givens; index++) {
        int64_t part = hwturn_use(turn, &turn->before->given[index], &turn->after->given[index], value);
        if (part < 0 || part > INT64_MAX - 1 - sum) {
            return HWLINE_UNKNOWN;
        }
        sum += part;
    }
    return sum;
}

static bool hwturn_split(const hwturn *turn, const hwturn_dimension *dimension, hwparts *parts) {
    hwparts_level levels[HWLEVEL_MAX];
    uint32_t count = 0;
    if (dimension->use == HWREAD_CPU_US && memcmp(turn->before->threads.word, turn->after->threads.word, sizeof turn->after->threads.word) != 0) {
        return hwparts_split(NULL, count, HWLINE_UNKNOWN, parts);
    }
    for (uint32_t index = 0; index < turn->after->levels; index++) {
        int64_t limit = turn->after->level[index].value[dimension->limit];
        if (limit != INT64_MAX) {
            int64_t use = hwturn_use(turn, &turn->before->level[index], &turn->after->level[index], dimension->use);
            levels[count++] = (hwparts_level){limit, hwparts_room(limit, use)};
        }
    }
    return hwparts_split(levels, count, hwturn_sum(turn, dimension->use), parts);
}

static void hwturn_parts(const hwturn *turn, hwline *line) {
    line->value[HWLINE_BENT] = 0;
    for (uint32_t index = 0; index < sizeof hwturn_dimensions / sizeof hwturn_dimensions[0]; index++) {
        const hwturn_dimension *dimension = &hwturn_dimensions[index];
        hwparts parts;
        (void)hwturn_split(turn, dimension, &parts);
        line->value[dimension->size] = parts.size;
        line->value[dimension->ours] = parts.ours;
        line->value[dimension->others] = parts.others;
        line->value[dimension->free] = parts.free;
        line->value[HWLINE_BENT] += parts.bent ? 1 : 0;
    }
}

static int64_t hwturn_wait(const hwturn *turn, hwread_value value) {
    int64_t wait = HWLINE_UNKNOWN;
    if (turn->before->whole == turn->after->whole) {
        wait = hwturn_rate(turn, &turn->before->level[turn->before->whole], &turn->after->level[turn->after->whole], value);
    }
    return wait < HWTURN_MILLE ? wait : HWTURN_MILLE;
}

static int64_t hwturn_wait_ours(const hwturn *turn, hwread_value value) {
    int64_t highest = 0;
    for (uint32_t index = 0; index < turn->after->givens; index++) {
        int64_t wait = hwturn_rate(turn, &turn->before->given[index], &turn->after->given[index], value);
        if (wait < 0) {
            return wait;
        }
        highest = wait > highest ? wait : highest;
    }
    return highest < HWTURN_MILLE ? highest : HWTURN_MILLE;
}

static int64_t hwturn_held(const hwturn *turn) {
    int64_t highest = HWLINE_UNKNOWN;
    for (uint32_t index = 0; index < turn->after->givens; index++) {
        const hwread_group *before = &turn->before->given[index];
        const hwread_group *after = &turn->after->given[index];
        int64_t periods = hwturn_growth(before, after, HWREAD_CPU_PERIODS);
        int64_t held = hwturn_growth(before, after, HWREAD_CPU_HELD);
        if (periods < 0 || held < 0) {
            return HWLINE_UNKNOWN;
        }
        held = periods > held ? held * HWTURN_MILLE / periods : HWTURN_MILLE;
        highest = periods > 0 && held > highest ? held : highest;
    }
    return highest;
}

static void hwturn_waits(const hwturn *turn, hwline *line) {
    line->value[HWLINE_CPU_WAIT] = hwturn_wait(turn, HWREAD_CPU_WAIT_US);
    line->value[HWLINE_CPU_WAIT_OURS] = hwturn_wait_ours(turn, HWREAD_CPU_WAIT_US);
    line->value[HWLINE_MEM_WAIT] = hwturn_wait(turn, HWREAD_MEM_WAIT_US);
    line->value[HWLINE_MEM_WAIT_OURS] = hwturn_wait_ours(turn, HWREAD_MEM_WAIT_US);
    line->value[HWLINE_IO_WAIT] = hwturn_wait(turn, HWREAD_IO_WAIT_US);
    line->value[HWLINE_IO_WAIT_OURS] = hwturn_wait_ours(turn, HWREAD_IO_WAIT_US);
}

bool hwturn_fill(const hwshot *before, const hwshot *after, hwline *line) {
    hwturn turn = {before, after, line->span_ms};
    bool known = line->span_ms > 0u && before->levels == after->levels && before->givens == after->givens;
    memset(line->value, UINT8_MAX, sizeof line->value);
    if (!known) {
        return false;
    }
    hwturn_parts(&turn, line);
    line->value[HWLINE_CPU_OURS_LIMIT] = hwturn_sum(&turn, HWREAD_CPU_LIMIT);
    line->value[HWLINE_CPU_OURS_HELD] = hwturn_held(&turn);
    line->value[HWLINE_MEM_OURS_LIMIT] = hwturn_sum(&turn, HWREAD_MEM_LIMIT);
    line->value[HWLINE_MEM_CACHE] = after->level[after->whole].value[HWREAD_MEM_CACHE];
    line->value[HWLINE_MEM_TMPFS] = after->level[after->whole].value[HWREAD_MEM_TMPFS];
    line->value[HWLINE_MEM_TMPFS_OURS] = hwturn_sum(&turn, HWREAD_MEM_TMPFS);
    hwturn_waits(&turn, line);
    return true;
}
