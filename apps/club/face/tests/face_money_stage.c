#include "apps/club/face/tests/face_money_stage.h"

#include <stdio.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/money/shared/money_venue/money_venue.h"
#include "systems/trade/mix/mix_attend/mix_attend.h"
#include "systems/trade/mix/mix_free/mix_free.h"
#include "systems/trade/mix/mix_scheme/mix_scheme.h"
#include "systems/trade/mix/mix_views/tests/mix_views_bench.h"

enum { STAGE_DRINKS = 101, STAGE_FOOD = 102, STAGE_DOOR = 103, STAGE_LAGER = 501, STAGE_RUM = 502, STAGE_ENTRY = 503 };
enum { STAGE_RATE_FACT = 100, STAGE_ONE_IN = 4, STAGE_COST_CENTS = 1234, STAGE_COST_STEP = 335, STAGE_NAME_BYTES = 46 };
enum { STAGE_HALF = 40, STAGE_MANY = 2 * STAGE_HALF + 1 };

static const mix_kit_line stage_bar[] = {{"1001", 40000, 180000, 0}, {"1002", 10000, 90000, 0}};
static const mix_kit_line stage_door[] = {{"2001", 60000, 90000, 0}, {"2002", 25000, 50550, 0}};

static uint32_t stage_asked;
static const mix_sales_book *stage_book;
static mix_attend_book stage_entries;
static mix_scheme_book stage_schemes;
static mix_free_book stage_free;
static costs_book stage_costs;
static money_venue_venue stage_venue;

static void stage_menu(void) {
    stage_book = mix_sales_kit_reset();
    kit_category(STAGE_DRINKS, "Beer");
    kit_category(STAGE_FOOD, "Spirits");
    kit_category(STAGE_DOOR, "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4");
    kit_item("1001", STAGE_LAGER, STAGE_DRINKS);
    kit_item("1002", STAGE_RUM, STAGE_FOOD);
    kit_item("2001", STAGE_ENTRY, STAGE_DOOR);
    kit_item("2002", STAGE_ENTRY + 1, STAGE_DOOR);
    kit_item_name(STAGE_LAGER, "Lager");
    kit_item_name(STAGE_RUM, "Rum");
    kit_item_name(STAGE_ENTRY, "Entry");
    kit_item_name(STAGE_ENTRY + 1, "Entry late");
}

static void stage_long_names(uint32_t index, char inventory[8], char name[64]) {
    uint32_t place = index % STAGE_HALF;
    (void)snprintf(inventory, 8, "%c%02u%s", index < STAGE_HALF ? '3' : '4', place, index == 2 * STAGE_HALF ? "x" : "");
    (void)snprintf(name, 64, "A very long invented name of a group %02u", place);
}

void face_money_stage_longest(void) {
    static char inventory[STAGE_MANY][8];
    static char name[64];
    static mix_kit_line lines[STAGE_MANY];
    for (uint32_t index = 0; index < STAGE_MANY; index++) {
        stage_long_names(index, inventory[index], name);
        if (index < STAGE_HALF) kit_category(200 + index, name);
        kit_item(inventory[index], 1000 + index, index < STAGE_HALF ? 200 + index : STAGE_DOOR);
        kit_item_name(1000 + index, name);
        lines[index] = (mix_kit_line){inventory[index], 1000, (int32_t)(1000 + index * 101), 0};
        views_sell(&(views_receipt){.receipt = 100 + index, .night = SHEET_KIT_NIGHT, .minutes_after_noon = 660,
                                    .reg = index < STAGE_HALF ? MIX_REG_BAR : MIX_REG_DOOR, .status = MIX_STATUS_NORMAL,
                                    .count = 1, .lines = &lines[index]});
    }
}

static void stage_sell(uint32_t receipt, uint8_t cash_register, const mix_kit_line *lines) {
    views_sell(&(views_receipt){.receipt = receipt, .night = SHEET_KIT_NIGHT, .minutes_after_noon = 660, .reg = cash_register,
                                .status = MIX_STATUS_NORMAL, .count = 2, .lines = lines});
}

void face_money_stage_begin(void) {
    static const sheet_kit_money evening = {.bar = 290500, .door = 140550, .cash = 142250, .card = 310000, .tip = 21200};
    stage_asked = 0;
    stage_menu();
    stage_sell(1, MIX_REG_BAR, stage_bar);
    stage_sell(2, MIX_REG_DOOR, stage_door);
    sheet_kit_reset();
    testfit_sure(sheet_kit_night(SHEET_KIT_NIGHT, MONEY_SOURCE_RECEIPTS, &evening) != NULL);
    sheet_kit_taken_up_to(SHEET_KIT_NIGHT);
    sheet_kit_terminal(SHEET_KIT_NIGHT, 4800);
}

void face_money_stage_night(uint8_t source, int64_t bar_cents, uint32_t lines, bool taken) {
    const sheet_kit_money evening = {.bar = bar_cents, .door = 140550, .cash = 142250, .card = 310000};
    stage_asked = 0;
    stage_menu();
    if ((lines & 1u) != 0u) stage_sell(1, MIX_REG_BAR, stage_bar);
    if ((lines & 2u) != 0u) stage_sell(2, MIX_REG_DOOR, stage_door);
    sheet_kit_reset();
    if (source != MONEY_SOURCE_NONE) testfit_sure(sheet_kit_night(SHEET_KIT_NIGHT, source, &evening) != NULL);
    if (taken) sheet_kit_taken_up_to(SHEET_KIT_NIGHT);
}

static void stage_cost_rate(uint32_t index) {
    money_costs_rate_set *said = &stage_costs.rate[stage_costs.n_rates].said;
    stage_costs.n_rates++;
    said->fact = STAGE_RATE_FACT + index;
    said->line = index + 1;
    said->amount_days = MONEY_COSTS_WEEKDAYS_ALL;
    said->state = MONEY_COSTS_RATE_IS_SET;
    said->estimated = index % STAGE_ONE_IN == 0;
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) said->amounts[day] = STAGE_COST_CENTS + (int64_t)index * STAGE_COST_STEP;
}

void face_money_stage_costs(face_money_costs given) {
    memset(&stage_costs, 0, sizeof stage_costs);
    stage_costs.n_lines = given.lines;
    stage_costs.last_fact = STAGE_RATE_FACT + given.lines;
    for (uint32_t index = 0; index < given.lines; index++) {
        costs_line *line = &stage_costs.line[index];
        line->fact = index + 1;
        line->how = index < given.unknown ? MONEY_COSTS_SHARE_OF_DOOR : MONEY_COSTS_PER_NIGHT;
        line->result = index < given.lines - given.below ? MONEY_COSTS_IS_COST : MONEY_COSTS_IS_INVESTMENT;
        (void)snprintf(line->name, sizeof line->name, "An invented cost with a very long name, no. %02u", index);
        line->name_bytes = STAGE_NAME_BYTES;
        stage_cost_rate(index);
    }
}

uint32_t face_money_stage_asked(void) {
    return stage_asked;
}

static const void *stage_sold_state(const char *name, size_t bytes) {
    if (strcmp(name, "mix.book") == 0 && bytes == sizeof(mix_sales_book)) return stage_book;
    if (strcmp(name, "mix.entries") == 0 && bytes == sizeof(mix_attend_book)) return &stage_entries;
    if (strcmp(name, "mix.schemes") == 0 && bytes == sizeof(mix_scheme_book)) return &stage_schemes;
    if (strcmp(name, "mix.free") == 0 && bytes == sizeof(mix_free_book)) return &stage_free;
    return NULL;
}

static const void *stage_cost_state(const char *name, size_t bytes) {
    if (strcmp(name, "money.costs") == 0 && bytes == sizeof stage_costs) return &stage_costs;
    if (strcmp(name, "money.venue") == 0 && bytes == sizeof stage_venue) return &stage_venue;
    return NULL;
}

const void *face_money_stage_state(void *context, const char *name, size_t bytes) {
    (void)context;
    if (strncmp(name, "money.", 6) == 0 || strncmp(name, "mix.", 4) == 0) stage_asked++;
    if (strncmp(name, "mix.", 4) == 0) return stage_sold_state(name, bytes);
    if (strcmp(name, "money.sales_shared") == 0 && bytes == sizeof(money_sales_shared_sales)) return sheet_kit_sales();
    if (strcmp(name, "money.bank") == 0 && bytes == sizeof(money_bank_bank)) return sheet_kit_bank();
    return stage_cost_state(name, bytes);
}
