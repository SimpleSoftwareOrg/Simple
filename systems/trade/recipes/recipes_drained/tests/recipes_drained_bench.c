#include "lib/sim/testfit/testfit.h"
#include "systems/trade/recipes/recipes_drained/tests/recipes_drained_bench.h"

#include <string.h>

enum { MICROS = 1000000, NIGHT_SOLD_ROOM = MIX_NIGHT_SOLD_BYTES + MIX_SOLD_MAX * sizeof(mix_sold_product) };

static recipes_book staged_recipes;
static recipes_sold_book staged_sold;
static recipes_drained_book staged_drained;
static _Alignas(16) unsigned char scratch[sizeof(recipes_drained_scratch)];
static drained_bench_run run;
static mix_sold_product sold_products[MIX_SOLD_MAX];
static uint16_t sold_count;
static int32_t sold_night;

void drained_bench_reset(void) {
    memset(&staged_recipes, 0, sizeof staged_recipes);
    memset(&staged_sold, 0, sizeof staged_sold);
    memset(&staged_drained, 0, sizeof staged_drained);
    sold_count = 0;
    sold_night = 0;
}

recipes_book *drained_bench_recipes(void) {
    return &staged_recipes;
}

recipes_sold_book *drained_bench_sold(void) {
    return &staged_sold;
}

recipes_drained_book *drained_bench_book(void) {
    return &staged_drained;
}

static void item(uint32_t pos_id, uint32_t group) {
    recipes_item *made = &staged_recipes.items[staged_recipes.item_count];
    made->pos_id = pos_id;
    made->groups[0] = group;
    made->group_count = group != 0u ? 1u : 0u;
    staged_recipes.item_count++;
}

void drained_bench_menu(void) {
    static const char entry[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";
    item(DRAINED_BENCH_GIN, 0);
    item(DRAINED_BENCH_TONIC, 0);
    item(DRAINED_BENCH_GIN_TONIC, 0);
    item(DRAINED_BENCH_TICKET, DRAINED_BENCH_GROUP_ENTRY);
    staged_recipes.categories[0].group = DRAINED_BENCH_GROUP_ENTRY;
    memcpy(staged_recipes.categories[0].name, entry, sizeof entry);
    staged_recipes.category_count = 1;
    staged_recipes.sizes[0] = (trade_drain_size){.stock = DRAINED_BENCH_GIN, .unit = RECIPES_UNIT_ML, .size_milli = 700000};
    staged_recipes.size_count = 1;
    drained_bench_recipe(DRAINED_BENCH_GIN_TONIC, DRAINED_BENCH_GIN, 50000);
    drained_bench_recipe(DRAINED_BENCH_GIN_TONIC, DRAINED_BENCH_TONIC, 1000);
}

void drained_bench_recipe(uint32_t product, uint32_t stock, int32_t amount_milli) {
    uint32_t place = 0;
    trade_drain_recipe *recipe;
    while (place < staged_recipes.recipe_count && staged_recipes.recipes[place].product != product) place++;
    recipe = &staged_recipes.recipes[place];
    if (place == staged_recipes.recipe_count) {
        memset(recipe, 0, sizeof *recipe);
        recipe->product = product;
        staged_recipes.recipe_count++;
    }
    recipe->parts[recipe->count] = (trade_drain_part){.stock = stock, .amount_milli = amount_milli};
    recipe->count++;
}

void drained_bench_sold_line(int32_t night, uint32_t product, int32_t quantity_milli, int64_t cents) {
    recipes_sold_night *slot = &staged_sold.nights[recipes_sold_slot(night)];
    if (sold_night != night) sold_count = 0;
    sold_night = night;
    sold_products[sold_count] = (mix_sold_product){.pos_id = product, .quantity_milli = quantity_milli, .cents = cents};
    sold_count++;
    if (slot->night != night) memset(slot, 0, sizeof *slot);
    slot->night = night;
    slot->lines[slot->count] = (trade_drain_sold){.product = product, .quantity_milli = quantity_milli};
    slot->count++;
    if (night > staged_sold.latest) staged_sold.latest = night;
}

static ev_head head_at(uint16_t kind, uint32_t bytes, int64_t time_s) {
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = time_s * MICROS};
    return head;
}

static void fold(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_s) {
    const ev_selector *selector = &recipes_drained_module.selectors[0];
    ev_head head = head_at(kind, bytes, time_s);
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *row = &selector->folds[index];
        if (row->kind == kind) row->fold(&staged_drained, &head, payload);
    }
}

void drained_bench_night_sold(int32_t night, int64_t time_s) {
    static unsigned char payload[NIGHT_SOLD_ROOM];
    mix_night_sold head = {.night = night, .count = sold_night == night ? sold_count : 0};
    uint32_t bytes = testfit_u32(sizeof head + head.count * sizeof(mix_sold_product));
    memcpy(payload, &head, sizeof head);
    memcpy(payload + sizeof head, sold_products, head.count * sizeof(mix_sold_product));
    fold(recipes_drained_module.selectors[0].folds[0].kind, payload, bytes, time_s);
}

void drained_bench_change(uint16_t kind, uint32_t key, int64_t time_s) {
    unsigned char payload[sizeof(recipes_size_set)] = {0};
    memcpy(payload, &key, sizeof key);
    fold(kind, payload, sizeof payload, time_s);
}

void drained_bench_article(uint32_t product, int32_t pack_milli, int64_t time_s) {
    uint8_t unit = product >= RECIPES_KEEP_OWN_STOCK_MIN ? SUPPLY_UNIT_ML : SUPPLY_UNIT_PIECE;
    supply_article_set event = {.unit = unit, .pack_milli = pack_milli, .stock = product};
    staged_recipes.links[staged_recipes.link_count] = (recipes_link){.stock = product, .pack_milli = pack_milli, .unit = unit};
    staged_recipes.link_count++;
    fold(recipes_drained_module.selectors[0].folds[8].kind, &event, sizeof event, time_s);
}

static unsigned char *reserve(ev_out *out, uint16_t kind, uint32_t len) {
    drained_bench_run *into = out->host;
    drained_bench_emit *emit;
    if (into->count >= DRAINED_BENCH_EMITS || len > sizeof into->emits[0].payload) return NULL;
    emit = &into->emits[into->count];
    emit->kind = kind;
    emit->bytes = len;
    into->count++;
    return emit->payload;
}

static void commit(ev_out *out) {
    drained_bench_run *into = out->host;
    into->commits++;
}

static void *scratch_of(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof scratch;
    return scratch;
}

static const ev_out_ops reserve_out_ops = {.reserve = reserve, .commit = commit, .scratch = scratch_of};

const drained_bench_run *drained_bench_handle(uint16_t handler, int64_t time_s) {
    static const unsigned char zero[NIGHT_SOLD_ROOM];
    ev_view_read reads[3] = {{.state = &staged_drained, .bytes = sizeof staged_drained},
                             {.state = &staged_recipes, .bytes = sizeof staged_recipes},
                             {.state = &staged_sold, .bytes = sizeof staged_sold}};
    ev_view view = {.reads = reads, .read_count = 3};
    ev_out out = {.ops = &reserve_out_ops, .host = &run};
    const ev_handler *row = &recipes_drained_module.handlers[handler];
    ev_head head = head_at(row->kind, row->least, time_s);
    memset(&run, 0, sizeof run);
    row->handle(&view, &head, zero, &out);
    return &run;
}

const drained_bench_run *drained_bench_tick(int64_t time_s) {
    const drained_bench_run *got = drained_bench_handle(0, time_s);
    for (uint32_t index = 0; index < got->count; index++) {
        if (got->emits[index].kind == RECIPES_NIGHT_DRAINED) {
            fold(RECIPES_NIGHT_DRAINED, got->emits[index].payload, got->emits[index].bytes, time_s);
        }
    }
    return got;
}

uint32_t drained_bench_sent(const drained_bench_run *got) {
    uint32_t sent = 0;
    for (uint32_t index = 0; index < got->count; index++) sent += got->emits[index].kind == RECIPES_NIGHT_DRAINED;
    return sent;
}

bool drained_bench_night(const drained_bench_run *got, uint32_t index, recipes_night_drained *head, recipes_drained_stock *first) {
    const drained_bench_emit *emit;
    if (index >= got->count || got->emits[index].kind != RECIPES_NIGHT_DRAINED) return false;
    emit = &got->emits[index];
    memcpy(head, emit->payload, sizeof *head);
    memset(first, 0, sizeof *first);
    if (head->count > 0u) memcpy(first, emit->payload + sizeof *head, sizeof *first);
    return emit->bytes == sizeof *head + head->count * sizeof *first;
}

bool drained_bench_wake(const drained_bench_run *got, clock_wake *wake) {
    for (uint32_t index = 0; index < got->count; index++) {
        if (got->emits[index].kind != RECIPES_CLOCK_WAKE) continue;
        memcpy(wake, got->emits[index].payload, sizeof *wake);
        return true;
    }
    return false;
}
