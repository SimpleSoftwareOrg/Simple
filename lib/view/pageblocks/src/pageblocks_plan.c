#include "lib/view/pageblocks/src/pageblocks_internal.h"
#include "lib/view/words/words.h"

enum { PLAN_CLASS_LAST = SCREENBLOCK_CLASSES };

static const char plan_no_page[] = "There is no such page for you.";
static const char plan_closed[] = "Not for this login: ";
static const char plan_changed[] = "This page changed while it was being made. Load it again.";

const pageblocks_bound *pageblocks_bound_of(const pageblocks *look, uint32_t index) {
    const pageblocks_bound *bound = look->plan.blocks[index].bound;
    return bound != NULL && bound->part != NULL ? bound : NULL;
}

static void plan_classes(pageblocks *look) {
    for (uint32_t class = 1; class <= PLAN_CLASS_LAST; class++) {
        if (!pageblocks_class_open(look, class)) look->classes_left_out |= UINT32_C(1) << class;
    }
}

static bool plan_from_denied(const pageblocks *look, const pageblocks_bound *bound, uint32_t first, uint32_t place) {
    const face_source *sources = bound->part->drawn->sources;
    for (uint32_t index = 0; index < sources[place].from_count * place; index++) {
        const face_from *from = &sources[place].from[index / place];
        uint32_t earlier = index % place;
        bool same = core_str_eq(core_str_from_cstr(sources[earlier].name), core_str_from_cstr(from->source));
        if (same && look->slots[first + earlier].denied) return true;
    }
    return false;
}

static bool plan_right(pageblocks *look, const pageblocks_bound *bound, uint32_t first, uint32_t place) {
    pageblocks_slot *slot = &look->slots[first + place];
    bool denied = !pageblocks_may(look, bound, place) || plan_from_denied(look, bound, first, place);
    slot->left_out = denied && bound->part->drawn->sources[place].extra;
    slot->denied = denied && !slot->left_out;
    return slot->denied;
}

static void plan_rights(pageblocks *look, const pageblocks_bound *bound, uint32_t first) {
    uint32_t count = bound->part->drawn->source_count;
    bool any = false;
    for (uint32_t place = 0; place < count; place++) any = plan_right(look, bound, first, place) || any;
    for (uint32_t place = 0; place < count; place++) {
        pageblocks_slot *slot = &look->slots[first + place];
        slot->denied = slot->denied || (any && pageblocks_joined(bound));
        slot->state = slot->denied || slot->left_out ? SCREENFRAME_DENIED : SCREENFRAME_FAILED;
    }
}

static void plan_block(pageblocks *look, uint32_t index) {
    uint32_t first = index * SCREENBLOCK_SOURCES;
    const pageblocks_bound *bound = pageblocks_bound_of(look, index);
    if (bound == NULL) return;
    plan_rights(look, bound, first);
    if (look->plan.blocks[index].folded) return;
    for (uint32_t place = 0; place < bound->part->drawn->source_count; place++) {
        pageblocks_slot *slot = &look->slots[first + place];
        if (slot->state == SCREENFRAME_DENIED || look->unread == PAGEBLOCKS_OPEN) continue;
        slot->phase = PAGEBLOCKS_WAITING;
        slot->from = look->unread;
        look->unread++;
    }
}

static void plan_slots(pageblocks *look) {
    look->slot_bytes = look->unread == 0 ? 0 : PAGEBLOCKS_KEPT_BYTES / look->unread;
    if (look->slot_bytes > PAGEBLOCKS_TEXT_BYTES) look->slot_bytes = PAGEBLOCKS_TEXT_BYTES;
    for (uint32_t index = 0; index < PAGEBLOCKS_SOURCES; index++) look->slots[index].from *= look->slot_bytes;
}

static void plan_way_home(pageblocks *look) {
    const pageblocks_rules *rules = look->own.asks.rules;
    blockpage_page *page = &look->plan.page;
    pageaddress home;
    core_str_t first = core_str_from_cstr("/");
    if (page->back.address.len > 0 || core_str_eq(look->own.ask.address, first)) return;
    if (!pageaddress_read(rules->addresses, rules->address_count, first, &home)) return;
    page->back = (blockpage_way){.address = first, .says = core_str_from_cstr(home.row->title)};
}

static core_str_t plan_fact(pageblocks *look, uint8_t kind, int64_t value, char place[PAGEBLOCKS_NOW_BYTES]) {
    core_buf_t out;
    if (!core_buf_init(&out, place, PAGEBLOCKS_NOW_BYTES)) return (core_str_t){0};
    core_buf_put_str(&out, face_words_plain(&look->told, kind, value));
    return core_buf_str(&out);
}

static void plan_told(pageblocks *look) {
    blockpage_page *page = &look->plan.page;
    look->told.base_offset_s = look->own.asks.rules->base_offset_s;
    look->told.today = words_shown_day(look->own.ask.now_utc, look->told.base_offset_s);
    page->charts_told = !look->own.ask.charts;
    page->classes_left_out = look->classes_left_out;
    page->today = plan_fact(look, ROWS_COLUMN_DAY, look->told.today, look->today);
    page->now = plan_fact(look, ROWS_COLUMN_MOMENT, look->own.ask.now_utc, look->now);
}

static void plan_page(pageblocks *look) {
    pageblocks_plan *plan = &look->plan;
    bool settled = look->found && look->own.anew > PAGEBLOCKS_ANEW;
    if (!look->found || settled) plan->block_count = 0;
    if (settled) plan->page.empty = core_str_from_cstr(plan_changed);
    if (!look->found) plan_way_home(look);
    if (!look->found && plan->page.empty.len == 0) plan->page.empty = core_str_from_cstr(plan_no_page);
    plan->page.block_count = plan->block_count;
    plan->page.closed = core_str_from_cstr(pageblocks_viewing(look) ? plan_closed : "");
    plan->page.route = look->own.ask.address;
    plan->page.wide = look->own.ask.wide;
    plan_told(look);
    pageblocks_place(look, &plan->page);
}

static void pageblocks_plan_columns(pageblocks_plan *plan) {
    uint32_t side_count = 0;
    uint32_t beside_count = 0;
    for (uint32_t index = 0; index < plan->block_count; index++) {
        const pageblocks_block *block = &plan->blocks[index];
        plan->page.broad = plan->page.broad || block->broad;
        if (!block->beside && !block->aside) continue;
        side_count++;
        if (block->beside) beside_count++;
    }
    bool pair = plan->page.wide >= BLOCKPAGE_PAIR_FROM && side_count > 0 && side_count < plan->block_count;
    plan->page.pair = pair;
    plan->page.thirds = pair && beside_count == 0;
}

static bool plan_counts(const pageblocks_plan *plan) {
    if (plan->value_count > SCREENDOC_PARAMETERS_MAX || plan->block_count > BLOCKPAGE_BLOCKS) return false;
    for (uint32_t index = 0; index < plan->block_count; index++) {
        if (plan->blocks[index].value_count > PAGEBLOCKS_SETTINGS) return false;
    }
    return true;
}

static bool plan_address(pageblocks *look) {
    const pageblocks_asks *asks = &look->own.asks;
    if (pageaddress_read(asks->rules->addresses, asks->rules->address_count, look->own.ask.address, &look->address)) return true;
    look->address = (pageaddress){0};
    return false;
}

static bool plan_room(pageblocks *look) {
    look->plan.room = &look->room_left;
    look->plan.scratch = &look->arena;
    return core_arena_init(&look->room_left, look->room, sizeof look->room);
}

bool pageblocks_make_plan(pageblocks *look) {
    pageblocks_plan *plan = &look->plan;
    if (!plan_room(look)) return false;
    look->found = plan_address(look);
    pageblocks_found found = look->own.asks.ops->plan(look->own.asks.context, look->found ? &look->address : NULL, &look->own.ask, plan);
    if (!look->found) look->address = plan->address;
    look->found = look->address.row != NULL && found == PAGEBLOCKS_PAGE;
    if (!plan_counts(plan)) return false;
    if (!pageblocks_own_plan(look)) return false;
    plan_classes(look);
    plan_page(look);
    pageblocks_plan_columns(plan);
    for (uint32_t index = 0; index < plan->block_count; index++) plan_block(look, index);
    plan_slots(look);
    pageblocks_after_plan(look);
    return true;
}
