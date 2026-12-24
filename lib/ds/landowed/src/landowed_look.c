#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landowed/landowed.h"
#include "lib/ds/landowed/src/landowed_internal.h"

uint32_t landowed_offer_of(const landowed *table, uint32_t change) {
    uint32_t index = 0;
    while (index < table->offer_count && table->offers[index].change.change != change) index++;
    return index;
}

uint32_t landowed_row_of(const landowed *table, const landowed_red *red) {
    uint32_t index = 0;
    while (index < table->row_count && (table->rows[index].check != red->check || table->rows[index].folder != red->folder)) index++;
    return index;
}

static bool names(const landowed_offer *offer, uint64_t folder) {
    for (uint32_t index = 0; index < offer->folder_count; index++) {
        if (offer->folders[index] == folder) return true;
    }
    return false;
}

static landowed_why judge(const landowed *table, const landowed_change *change, uint64_t folder) {
    uint32_t index = landowed_offer_of(table, change->change);
    const landowed_offer *offer = &table->offers[index];
    if (index == table->offer_count || offer->change.version != change->version) return LANDOWED_NOT_NAMED;
    if (!names(offer, folder)) return LANDOWED_NOT_NAMED;
    return offer->agreed != 0 ? LANDOWED_AGREED : LANDOWED_NOT_AGREED;
}

landowed_answer landowed_look(const landowed *table, const landowed_build *build, const landowed_red *red) {
    uint32_t row = landowed_row_of(table, red);
    landowed_answer answer = {LANDOWED_NOT_NAMED, 0, 0};
    if (row < table->row_count) return (landowed_answer){LANDOWED_OWED, table->rows[row].change, table->rows[row].landing};
    for (uint32_t index = 0; index < build->change_count && answer.why != LANDOWED_AGREED; index++) {
        landowed_why why = judge(table, &build->changes[index], red->folder);
        if (why > answer.why) answer = (landowed_answer){why, build->changes[index].change, 0};
    }
    return answer;
}

static bool came_before(const landowed_build *build, uint32_t red) {
    for (uint32_t index = 0; index < red; index++) {
        if (build->reds[index].check == build->reds[red].check && build->reds[index].folder == build->reds[red].folder) return true;
    }
    return false;
}

landowed_rc landowed_may_land(const landowed *table, const landowed_build *build) {
    uint32_t rows = table->row_count;
    for (uint32_t index = 0; index < build->red_count; index++) {
        landowed_why why = landowed_look(table, build, &build->reds[index]).why;
        if (why == LANDOWED_NOT_NAMED) return LANDOWED_RED_NOT_NAMED;
        if (why == LANDOWED_NOT_AGREED) return LANDOWED_RED_NOT_AGREED;
        if (why == LANDOWED_AGREED && !came_before(build, index)) rows++;
    }
    return rows > LANDOWED_ROWS ? LANDOWED_ROWS_FULL : LANDOWED_APPLIED;
}

bool landowed_holds_good(const landowed *table, uint32_t landing) {
    for (uint32_t index = 0; index < table->row_count; index++) {
        if (table->rows[index].landing <= landing) return true;
    }
    return false;
}

bool landowed_overdue(const landowed_row *row, uint32_t now_s) {
    return now_s >= row->since_s && now_s - row->since_s >= LANDOWED_OVERDUE_S;
}
