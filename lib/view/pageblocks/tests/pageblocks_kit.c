#include "lib/sim/testfit/testfit.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

#include <string.h>

#include "lib/view/pageblocks/tests/pageblocks_kit_parts.h"

enum { KIT_NOW = 1766750400, KIT_READ_ARENA = 4194304, KIT_FILL = 0xA5 };

const char blocks_kit_mark[] = "ZQ-HIDDEN-MARK";

static pageblocks kit_blocks;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char kit_blocks_arena[PAGEBLOCKS_ARENA_BYTES];
static char kit_blocks_lines[PAGEBLOCKS_LINES_BYTES];
static blocks_kit kit_one;

static const pageaddress_row kit_addresses[] = {
    {.name = "/", .pattern = "/", .title = "Today", .thing = "today", .area = 0, .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "/night/{night}", .pattern = "/night/{night}", .parent = "/", .title = "Day", .thing = "night", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "/night/{night}/seal", .pattern = "/night/{night}/seal", .parent = "/night/{night}", .title = "Seal", .thing = "seal"},
    {.name = "/loans", .pattern = "/loans", .parent = "/", .title = "Loans", .thing = "loans", .takes = 1 << PAGEADDRESS_AFTER},
};
static const may_area kit_area_rows[BLOCKS_AREAS] = {
    {.number = BLOCKS_SHELVES, .armed = 1, .name = "shelves", .says = "Shelves", .no_see = "no", .no_change = "no"},
    {.number = BLOCKS_MONEY, .armed = 1, .name = "money", .says = "Money", .no_see = "no", .no_change = "no"},
    {.number = BLOCKS_READERS, .armed = 1, .name = "readers", .says = "Readers", .no_see = "no", .no_change = "no"},
};
static const may_areas kit_area_list = {.rows = kit_area_rows, .count = BLOCKS_AREAS};
static const may_need kit_need_rows[] = {
    {.action = "library.loans", .kind = MAY_BASIC, .rule = MAY_ALL},
    {.action = "library.days", .kind = MAY_BASIC, .rule = MAY_ALL},
    {.action = "library.duty", .kind = MAY_AREA, .rule = MAY_ALL, .term = {{.area = BLOCKS_SHELVES, .level = MAY_SEE}}},
    {.action = "library.case", .kind = MAY_AREA, .rule = MAY_ALL, .term = {{.area = BLOCKS_READERS, .level = MAY_SEE}}},
};
static const may_need *const kit_need_parts[] = {kit_need_rows};
static const size_t kit_need_counts[] = {sizeof kit_need_rows / sizeof kit_need_rows[0]};
static const may_argument_row kit_argument_rows[] = {
    {.action = "library.loans", .argument = "brand", .term = {.area = BLOCKS_SHELVES, .level = MAY_SEE}},
    {.action = "library.loans", .argument = "night"},
    {.action = "library.duty", .argument = "night"},
};
static const may_needs kit_needs = {.parts = kit_need_parts, .part_counts = kit_need_counts, .part_count = 1, .areas = &kit_area_list,
                                    .arguments = kit_argument_rows, .argument_count = 3};
static screenblock_need kit_classes[BLOCKS_CLASS_ROWS];
static const char *const kit_class_words[BLOCKS_CLASS_ROWS] = {"this", "the team", "pay", "the money", "the readers", "addresses", "notes", "accounts",
                                                               "keys"};

static pageblocks_found kit_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    blocks_kit *kit = context;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Friday 26 December"), .person = core_str_from_cstr("Ash"),
                                  .owners = core_str_from_cstr("Linden"), .next_answered = true,
                                  .links = kit->links, .link_count = kit->link_count};
    if (address == NULL || kit->no_page || ask->now_utc != KIT_NOW) return PAGEBLOCKS_NO_PAGE;
    for (uint32_t index = 0; index < kit->block_count && index < BLOCKPAGE_BLOCKS; index++) plan->blocks[index] = kit->blocks[index];
    plan->block_count = kit->block_count;
    plan->thing = kit->thing;
    if (!kit->silent) plan->values[0] = kit->value;
    plan->value_count = kit->silent ? 0 : 1;
    if (kit->second.name.len > 0) {
        plan->values[plan->value_count] = kit->second;
        plan->value_count++;
    }
    return PAGEBLOCKS_PAGE;
}

static uint32_t kit_read_index(const char *read) {
    static const char *const names[BLOCKS_READS] = {"library.loans", "library.days", "library.duty", "library.case"};
    uint32_t index = 0;
    while (index < BLOCKS_READS - 1 && strcmp(names[index], read) != 0) index++;
    return index;
}

static core_str_t kit_noted(char place[BLOCKS_ASKED_BYTES], core_str_t text) {
    core_buf_t out;
    if (!core_buf_init(&out, place, BLOCKS_ASKED_BYTES)) return (core_str_t){0};
    core_buf_put_str(&out, text);
    return core_buf_str(&out);
}

static void kit_note_ask(blocks_kit_read *read, const pageblocks_source *source) {
    core_buf_t asked;
    read->calls++;
    read->after = kit_noted(read->after_text, source->after);
    read->only = kit_noted(read->only_text, source->only);
    testfit_sure(core_buf_init(&asked, read->asked, sizeof read->asked) && json_write(&asked, source->arguments));
}

static bool kit_asked_by(const blocks_kit *kit, const pageblocks_ask *ask) {
    if (kit->asking.person == NULL) return ask->asking->person == NULL && ask->asking->caller == MAY_CALLER_VIEWER;
    return ask->asking->person != NULL && ask->asking->person->person == kit->person.person;
}

static pageblocks_state kit_answer(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    blocks_kit *kit = context;
    uint32_t index = kit_read_index(source->look->read);
    blocks_kit_read *read = &kit->reads[index];
    rows_reply reply = {.fill = blocks_kit_fill(index), .subject = read, .table = source->look->thing,
                        .classes_left_out = read->careless ? 0 : source->classes_left_out};
    kit_note_ask(read, source);
    if (read->later > 0) {
        read->later--;
        return PAGEBLOCKS_LATER;
    }
    answer->before = read->before;
    answer->gone = read->gone;
    if (!kit_asked_by(kit, ask) || source->rows != ROWS_PAGE_ROWS) return PAGEBLOCKS_FAILED;
    if (!rows_collect(&reply, answer->place, answer->capacity, &answer->bytes)) return PAGEBLOCKS_FAILED;
    if (read->torn) answer->bytes--;
    return read->state;
}

static bool kit_opened(void *context, const pageblocks_ask *ask, const pageblocks_source *source) {
    blocks_kit *kit = context;
    if (!kit_asked_by(kit, ask) || source->look->class != FACE_STORED || kit->reads[BLOCKS_CASE].calls > 0) return false;
    kit->opened++;
    return kit->opens;
}

static bool kit_leads(void *context, const pageblocks_ask *ask, const pageaddress_row *page) {
    blocks_kit *kit = context;
    kit->led++;
    if (ask->asking->person->person != kit->person.person) return false;
    return kit->closed == NULL || strcmp(kit->closed, page->name) != 0;
}

static bool kit_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    const blocks_kit *kit = context;
    if (ask->asking == NULL || kit->nobody) return false;
    *moment = (pageblocks_moment){.store = kit->store, .now_ms = kit->now_ms, .now_s = kit->asking.now_s, .person = kit->person};
    return true;
}

static bool kit_late(void *context) {
    const blocks_kit *kit = context;
    return kit->steps >= kit->late_after;
}

static void kit_rules(blocks_kit *kit) {
    for (uint32_t index = 0; index < BLOCKS_CLASS_ROWS; index++) kit_classes[index] = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    kit_classes[ROWS_CLASS_MONEY - 1] = (screenblock_need){.kind = SCREENBLOCK_AREA, .rule = SCREENBLOCK_ALL, .term_count = 1,
                                                           .terms = {{.area = BLOCKS_MONEY, .level = SCREENBLOCK_SEE}}};
    kit_classes[ROWS_CLASS_GUEST - 1] = kit_classes[ROWS_CLASS_MONEY - 1];
    kit_classes[ROWS_CLASS_GUEST - 1].terms[0].area = BLOCKS_READERS;
    kit->rules = (pageblocks_rules){.addresses = kit_addresses, .address_count = sizeof kit_addresses / sizeof kit_addresses[0],
                                    .documents = &blocks_kit_documents, .needs = &kit_needs, .classes = kit_classes,
                                    .class_words = kit_class_words, .base_offset_s = 7200};
}

static void kit_reads(blocks_kit *kit) {
    static const char *const titles[BLOCKS_READS] = {"Lantern Book", "Winter Hours", "Fern", "Case Book"};
    for (uint32_t index = 0; index < BLOCKS_READS; index++) {
        kit->reads[index] = (blocks_kit_read){.title = titles[index], .hidden = blocks_kit_mark, .count = 2, .readers = 1, .day = 20448,
                                              
                                              .title_repeat = 1, .reader = "Reader Moss", .reader_repeat = 1, .state = PAGEBLOCKS_READ};
    }
}

static void kit_bind(blocks_kit *kit) {
    static pageblocks_bound bounds[PART_COUNT];
    core_arena_t arena;
    CORE_ARENA_START(&arena, kit_blocks_arena);
    for (uint32_t part = 0; part < PART_COUNT; part++) {
        if (bounds[part].part == NULL) testfit_sure(pageblocks_bind(&bounds[part], blocks_kit_part(part), &blocks_kit_documents, &arena));
        kit->bounds[part] = bounds[part];
    }
}

static const pageblocks_asks_ops kit_asks_ops = {
    .plan = kit_plan, .read = kit_answer, .opened = kit_opened, .late = kit_late, .now = kit_now, .leads = kit_leads};

blocks_kit *blocks_kit_begin(void) {
    blocks_kit *kit = &kit_one;
    memset(kit, 0, sizeof *kit);
    kit->person = (may_person){.person = 7, .flags = MAY_IS_ACTIVE};
    kit->asking = (may_asking){.person = &kit->person, .now_s = KIT_NOW, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    kit->ask = (pageblocks_ask){.asking = &kit->asking, .address = core_str_from_cstr("/"), .now_utc = KIT_NOW, .wide = 900};
    kit->asks = (pageblocks_asks){.context = kit, .ops = &kit_asks_ops, .rules = &kit->rules};
    kit->value = (pageblocks_value){.name = core_str_from_cstr("night"), .value = core_str_from_cstr("2025-12-26")};
    kit->late_after = BLOCKS_STEPS_MAX;
    kit->opens = true;
    kit->store = 1;
    kit->now_ms = 1;
    kit->wait_ms = BLOCKS_WAIT_MS;
    kit->arena = sizeof kit_blocks_arena;
    kit_rules(kit);
    kit_reads(kit);
    kit_bind(kit);
    return kit;
}

void blocks_kit_block(blocks_kit *kit, uint32_t part) {
    static const char *const keys[] = {"b1", "b2", "b3", "b4", "b5", "b6", "b7", "b8", "b9", "b10", "b11", "b12", "b13"};
    static const char *const titles[PART_COUNT] = {"Next", "Loans", "Team", "All of it", "One case", "That night", "Wide",
                                                   "Ways", "Both", "So many", "Joined", "Outside", "With more", "Lent"};
    kit->blocks[kit->block_count] = (pageblocks_block){.bound = &kit->bounds[part], .key = core_str_from_cstr(keys[kit->block_count]),
                                                       .title = core_str_from_cstr(titles[part])};
    kit->block_count++;
}

void blocks_kit_give(blocks_kit *kit, uint16_t area) {
    kit->person.rights[kit->person.count] = (may_right){.area = area, .level = MAY_SEE};
    kit->person.count++;
}

pageblocks *blocks_kit_look(size_t capacity) {
    if (!pageblocks_open(&kit_blocks, kit_blocks_arena, capacity)) return NULL;
    return &kit_blocks;
}

pageblocks *blocks_kit_held(void) {
    return &kit_blocks;
}

static bool kit_zero(const unsigned char *bytes, size_t count) {
    return count == 0 || (bytes[0] == 0 && memcmp(bytes, bytes + 1, count - 1) == 0);
}

bool blocks_kit_clean(void) {
    const pageblocks *look = &kit_blocks;
    bool own = look->plan.block_count == 0 && look->phase == 0 && look->page.count == 0;
    return own && kit_zero(kit_blocks_arena, look->capacity) && kit_zero(look->answer, sizeof look->answer) &&
           kit_zero(look->kept, sizeof look->kept) && kit_zero((const unsigned char *)look->page.data_bytes, sizeof look->page.data_bytes) &&
           kit_zero((const unsigned char *)look->words, sizeof look->words) && kit_zero((const unsigned char *)look->asked, sizeof look->asked);
}

static uint32_t kit_calls(const blocks_kit *kit) {
    uint32_t calls = 0;
    for (uint32_t index = 0; index < BLOCKS_READS; index++) calls += kit->reads[index].calls;
    return calls;
}

bool blocks_kit_start(blocks_kit *kit) {
    pageblocks *look = blocks_kit_look(kit->arena);
    memset(kit_blocks_lines, 0, sizeof kit_blocks_lines);
    if (kit->measures) memset(kit_blocks_arena, KIT_FILL, kit->arena);
    CORE_BUF_START(&kit->lines, kit_blocks_lines);
    kit->steps = 0;
    kit->most_calls = 0;
    kit->waits = 0;
    kit->cut = false;
    return look != NULL && pageblocks_begin(look, &kit->ask, &kit->asks);
}

static uint32_t kit_arena_used(void) {
    uint32_t used = kit_one.arena;
    while (used > 0 && kit_blocks_arena[used - 1] == KIT_FILL) used--;
    return used;
}

pageblocks_turn blocks_kit_step(blocks_kit *kit) {
    uint32_t before = kit_calls(kit);
    pageblocks_turn turn = pageblocks_step(&kit_blocks, &kit->lines);
    uint32_t calls = kit_calls(kit) - before;
    kit->cut = kit->cut || kit_blocks.slots[0].cut;
    if (calls > kit->most_calls) kit->most_calls = calls;
    if (turn == PAGEBLOCKS_WAITS) {
        kit->waits++;
        kit->now_ms += kit->wait_ms;
    }
    if (turn == PAGEBLOCKS_MORE || turn == PAGEBLOCKS_WAITS) {
        uint32_t used = kit->measures ? kit_arena_used() : 0;
        if (used > kit->arena_most) kit->arena_most = used;
    }
    kit->steps++;
    return turn;
}

pageblocks_turn blocks_kit_run(blocks_kit *kit) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    if (!blocks_kit_start(kit)) return PAGEBLOCKS_BROKEN;
    while ((turn == PAGEBLOCKS_MORE || turn == PAGEBLOCKS_WAITS) && kit->steps < BLOCKS_STEPS_MAX) turn = blocks_kit_step(kit);
    return turn;
}

const char *blocks_kit_lines(void) {
    return kit_blocks_lines;
}

bool blocks_kit_says(const char *words) {
    return strstr(kit_blocks_lines, words) != NULL;
}

uint32_t blocks_kit_count(const char *words) {
    uint32_t count = 0;
    for (const char *place = strstr(kit_blocks_lines, words); place != NULL; place = strstr(place + 1, words)) count++;
    return count;
}

bool blocks_kit_leaks(void) {
    size_t length = strlen(blocks_kit_mark);
    size_t left = sizeof kit_blocks_lines;
    for (const char *place = kit_blocks_lines; place != NULL && left >= length;) {
        if (memcmp(place, blocks_kit_mark, length) == 0) return true;
        left--;
        const char *next = memchr(place + 1, blocks_kit_mark[0], left);
        if (next != NULL) left -= (size_t)(next - place) - 1;
        place = next;
    }
    return false;
}

bool blocks_kit_sound(void) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[KIT_READ_ARENA];
    core_str_t rest = core_str_from_cstr(kit_blocks_lines);
    core_str_t line = {0};
    core_arena_t arena;
    uint32_t lines = 0;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        const json_value_t *value = NULL;
        json_limits_t limits = json_limits_default();
        if (!core_arena_init(&arena, bytes, sizeof bytes) || json_parse(&arena, line, &limits, (json_output_t){&value, NULL}) != JSON_OK) return false;
        lines++;
    }
    return lines > 1 && rest.len == 0;
}
