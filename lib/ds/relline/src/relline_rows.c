#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/relline/relline.h"
#include "lib/ds/relline/src/relline_internal.h"

enum { MIN_PAIR_ROWS = 2 };

static bool is_same(const relline_change *left, const relline_change *right) {
    return left->number == right->number && left->version == right->version;
}

bool relline_holds(const relline_release *release, const relline_change *change) {
    if (release == NULL) return false;
    if (change->version <= release->version) return true;
    for (uint32_t index = 0; index < release->repair_count; index++) {
        if (is_same(&release->repairs[index], change)) return true;
    }
    return false;
}

bool relline_begin(relline *line, uint32_t app) {
    if (app >= RELLINE_APPS) return false;
    memset(line, 0, sizeof *line);
    line->app = app;
    return true;
}

const relline_release *relline_find(const relline *line, uint32_t number) {
    bool kept = number <= line->newest && line->newest - number < line->kept;
    return kept ? &line->releases[number % RELLINE_RELEASES] : NULL;
}

relline_rc relline_forget(relline *line) {
    if (line->kept < MIN_PAIR_ROWS) return RELLINE_LAST_ONE;
    line->kept--;
    return RELLINE_DONE;
}

const relline_change *relline_unapproved(const relline_release *release, uint32_t place) {
    uint32_t passed = 0;
    for (uint32_t index = 0; index < release->change_count; index++) {
        if (release->changes[index].approval != 0) continue;
        if (passed == place) return &release->changes[index];
        passed++;
    }
    return NULL;
}
