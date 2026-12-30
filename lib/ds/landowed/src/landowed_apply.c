#include <stdint.h>
#include <string.h>

#include "lib/ds/landowed/landowed.h"
#include "lib/ds/landowed/src/landowed_internal.h"

typedef landowed_rc (*fact_rule)(landowed *table, const landowed_fact *fact);

static landowed_rc name_breaks(landowed *table, const landowed_fact *fact) {
    uint32_t index = landowed_offer_of(table, fact->change.change);
    landowed_offer *offer = &table->offers[index];
    if (fact->folder_count == 0) return LANDOWED_NO_FOLDERS;
    if (fact->folder_count > LANDOWED_FOLDERS) return LANDOWED_TOO_MANY_FOLDERS;
    if (index == LANDOWED_OFFERS) return LANDOWED_OFFERS_FULL;
    if (index < table->offer_count && fact->change.version <= offer->change.version) return LANDOWED_OLD_VERSION;
    if (index == table->offer_count) table->offer_count++;
    memset(offer, 0, sizeof *offer);
    offer->change = fact->change;
    offer->folder_count = fact->folder_count;
    memcpy(offer->folders, fact->folders, fact->folder_count * sizeof offer->folders[0]);
    return LANDOWED_APPLIED;
}

static landowed_rc agree(landowed *table, const landowed_fact *fact) {
    uint32_t index = landowed_offer_of(table, fact->change.change);
    landowed_offer *offer = &table->offers[index];
    if (index == table->offer_count || offer->change.version != fact->change.version) return LANDOWED_NO_SUCH_OFFER;
    if (offer->agreed != 0) return LANDOWED_AGREED_ALREADY;
    offer->agreed = 1;
    return LANDOWED_APPLIED;
}

static void drop_offer(landowed *table, uint32_t change) {
    uint32_t index = landowed_offer_of(table, change);
    landowed_offer *offers = table->offers;
    if (index == table->offer_count) return;
    table->offer_count--;
    memmove(&offers[index], &offers[index + 1u], (table->offer_count - index) * sizeof offers[0]);
}

static landowed_rc go(landowed *table, const landowed_fact *fact) {
    if (landowed_offer_of(table, fact->change.change) == table->offer_count) return LANDOWED_NO_SUCH_OFFER;
    drop_offer(table, fact->change.change);
    return LANDOWED_APPLIED;
}

static void owe(landowed *table, const landowed_fact *fact, const landowed_red *red) {
    uint32_t index = landowed_row_of(table, red);
    landowed_row row = {.folder = red->folder, .check = red->check, .landing = fact->landing, .since_s = fact->time_s};
    if (index == table->row_count) {
        row.change = landowed_look(table, &fact->build, red).change;
        table->rows[index] = row;
        table->row_count++;
    }
    table->rows[index].red_landing = fact->landing;
}

static landowed_rc land(landowed *table, const landowed_fact *fact) {
    const landowed_build *build = &fact->build;
    landowed_rc answer = landowed_may_land(table, build);
    if (fact->landing <= table->newest_landing) return LANDOWED_OLD_LANDING;
    if (answer != LANDOWED_APPLIED) return answer;
    for (uint32_t index = 0; index < build->red_count; index++) owe(table, fact, &build->reds[index]);
    for (uint32_t index = 0; index < build->change_count; index++) drop_offer(table, build->changes[index].change);
    table->newest_landing = fact->landing;
    return LANDOWED_APPLIED;
}

static landowed_rc open_task(landowed *table, const landowed_fact *fact) {
    uint32_t index = landowed_row_of(table, &fact->red);
    if (index == table->row_count) return LANDOWED_NOT_OWED;
    if (fact->task == 0) return LANDOWED_NO_TASK;
    table->rows[index].task = fact->task;
    return LANDOWED_APPLIED;
}

static landowed_rc pay(landowed *table, const landowed_fact *fact) {
    uint32_t index = landowed_row_of(table, &fact->red);
    landowed_row *rows = table->rows;
    if (index == table->row_count) return LANDOWED_NOT_OWED;
    if (fact->landing <= rows[index].red_landing) return LANDOWED_OLD_GREEN;
    if (fact->landing > table->newest_landing) return LANDOWED_NO_SUCH_LANDING;
    table->row_count--;
    memmove(&rows[index], &rows[index + 1u], (table->row_count - index) * sizeof rows[0]);
    return LANDOWED_APPLIED;
}

static const fact_rule rules[] = {
    [LANDOWED_BREAKS_NAMED] = name_breaks,
    [LANDOWED_BREAKS_AGREED] = agree,
    [LANDOWED_OFFER_GONE] = go,
    [LANDOWED_LANDED] = land,
    [LANDOWED_TASK_OPENED] = open_task,
    [LANDOWED_CHECK_GREEN] = pay,
};

landowed_rc landowed_apply(landowed *table, const landowed_fact *fact) {
    uint32_t kind = (uint32_t)fact->kind;
    if (kind == LANDOWED_NO_FACT || kind >= sizeof rules / sizeof rules[0]) return LANDOWED_UNKNOWN_FACT;
    return rules[kind](table, fact);
}
