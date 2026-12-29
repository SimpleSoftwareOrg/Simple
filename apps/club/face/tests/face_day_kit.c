#include "apps/club/face/tests/face_day_kit.h"

#include <string.h>

#include "apps/club/face/face_bar_words.h"
#include "apps/club/face/reach/face_blocks_at.h"
#include "apps/club/face/face_collect_posts.h"
#include "apps/club/face/face_day_words.h"
#include "apps/club/face/face_knowhow_words.h"
#include "apps/club/face/face_money_words.h"
#include "apps/club/face/face_posts_words.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/screens/screens_blocks.h"
#include "apps/club/face/tests/face_money_stage.h"
#include "apps/club/face/tests/face_posts_stage.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/front/system/front_needs.h"

enum { KIT_ADDRESSES = 10 };

const uint32_t face_day_kit_widths[DAY_KIT_WIDTHS] = {320, 390, 768, 1280};
static const pageaddress_row kit_addresses[KIT_ADDRESSES] = {
    {.name = "/", .pattern = "/", .title = "Tonight", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "/shifts", .pattern = "/shifts", .parent = "/", .title = "My shifts", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "/night/{night}", .pattern = "/night/{night}", .parent = "/", .title = "Night", .thing = "night", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "/bar", .pattern = "/bar", .title = "Bar", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "/bar/group/{till}", .pattern = "/bar/group/{till}", .parent = "/bar", .title = "Menu and prices", .thing = "group",
     .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "/bar/{till}", .pattern = "/bar/{till}", .parent = "/bar", .title = "Menu and prices", .thing = "product", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "knowhow", .pattern = "/knowhow", .title = "Know-how", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "/knowhow/{line}", .pattern = "/knowhow/{line}", .parent = "/knowhow", .title = "Know-how", .thing = "article",
     .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "posts", .pattern = "/posts", .title = "Posts", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "/posts/{form}", .pattern = "/posts/{form}", .parent = "posts", .title = "Post", .thing = "post", .takes = 1 << PAGEADDRESS_AFTER},
};
static face_day_kit kit_one;
static pageblocks kit_look;
static face_day_scratch kit_scratch;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char kit_arena[PAGEBLOCKS_ARENA_BYTES];
static char kit_lines[PAGEBLOCKS_LINES_BYTES];

const screenblock_drawn *face_day_kit_drawn(const char *block) {
    for (uint32_t index = 0; index < FACE_BLOCKS_ALL; index++) {
        if (strcmp(face_block_at(index)->name, block) == 0) return face_block_at(index);
    }
    return NULL;
}

const screenblock_row *face_day_kit_row(const char *block) {
    for (size_t index = 0; index < screens_blocks.row_count; index++) {
        if (strcmp(screens_blocks.rows[index].name, block) == 0) return &screens_blocks.rows[index];
    }
    return NULL;
}

static bool kit_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    const face_day_kit *kit = context;
    *moment = (pageblocks_moment){.store = 1, .now_ms = 1, .now_s = ask->now_utc, .person = kit->person};
    return true;
}

static const void *kit_state(void *context, const char *name, size_t bytes) {
    const face_day_kit *kit = context;
    const void *held = face_day_stage_state(kit->stage, name, bytes);
    if (held == NULL && kit->has_money) return face_money_stage_state(NULL, name, bytes);
    return held == NULL && kit->has_posts ? face_posts_stage_state(NULL, name, bytes) : held;
}

static const pageblocks_words *kit_posts_words(const face_day_kit *kit, const char *name) {
    face_day_kit *own = &kit_one;
    const face_day_from from = {.context = own, .state = kit_state, .scratch = &kit_scratch};
    const face_day_ask ask = {.person = kit->person.person, .owner = (kit->person.flags & MAY_IS_OWNER) != 0};
    return face_posts_words_of(name, face_reads_posts(&from, &ask));
}

static void kit_plan_block(const face_day_kit *kit, uint32_t index, pageblocks_block *block) {
    const char *name = kit->bounds[index].part->drawn->name;
    const pageblocks_words *posts = kit_posts_words(kit, name);
    *block = kit->blocks[index];
    block->bound = &kit->bounds[index];
    if (posts != NULL) block->words = posts;
    if (strcmp(name, "my_shifts") == 0) block->words = &kit->words;
    if (strcmp(name, "coming") == 0 && kit->later[0] == '1') block->words = face_words_coming_later;
    block->values[0] = (pageblocks_value){.name = core_str_from_cstr("days"), .value = core_str_from_cstr(kit->days)};
    block->values[1] = (pageblocks_value){.name = core_str_from_cstr("rows"), .value = core_str_from_cstr(kit->rows)};
    block->values[2] = (pageblocks_value){.name = core_str_from_cstr("later"), .value = core_str_from_cstr(kit->later)};
    block->value_count = 3;
}

static pageblocks_found kit_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    const face_day_kit *kit = context;
    if (address == NULL || ask->asking->person == NULL) return PAGEBLOCKS_NO_PAGE;
    plan->page = (blockpage_page){.title = core_str_from_cstr(kit->title), .as_of = core_str_from_cstr(kit->clock),
                                  .person = core_str_from_cstr("Anna Example"), .owners = core_str_from_cstr("Clara Example"), .next_answered = true,
                                  .links = kit->links, .link_count = kit->link_count};
    for (uint32_t index = 0; index < kit->block_count; index++) kit_plan_block(kit, index, &plan->blocks[index]);
    plan->block_count = kit->block_count;
    plan->values[0] = (pageblocks_value){.name = core_str_from_cstr("night"), .value = kit->night};
    plan->values[1] = (pageblocks_value){.name = core_str_from_cstr("thing"), .value = core_str_from_cstr(kit->thing)};
    plan->value_count = 2;
    return PAGEBLOCKS_PAGE;
}

static pageblocks_state kit_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    const face_day_kit *kit = context;
    face_day_from from = {.context = context, .state = kit_state, .scratch = &kit_scratch};
    face_day_ask day = {.look = source->look, .arguments = source->arguments, .after = source->after, .now_utc = ask->now_utc,
                        .person = ask->asking->person->person, .rows = source->rows, .tonight_drawn = kit->tonight_drawn,
                        .owner = (ask->asking->person->flags & MAY_IS_OWNER) != 0, .may_press = kit->may_press};
    face_day_answer read = {.place = answer->place, .capacity = answer->capacity};
    bool whole = face_collect_day(&from, &day, &read);
    answer->bytes = read.bytes;
    answer->before = read.before;
    answer->gone = read.gone;
    return whole ? PAGEBLOCKS_READ : PAGEBLOCKS_FAILED;
}

static bool kit_leads(void *context, const pageblocks_ask *ask, const pageaddress_row *page) {
    const face_day_kit *kit = context;
    return ask->asking->person != NULL && strcmp(page->name, kit->closed_page) != 0;
}

static void kit_rules(face_day_kit *kit) {
    kit->rules = (pageblocks_rules){.addresses = kit_addresses, .documents = &club_documents, .needs = &front_needs, .classes = club_class_needs,
                                    .class_words = club_class_words, .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S, .address_count = KIT_ADDRESSES};
    kit->asks = (pageblocks_asks){.context = kit, .rules = &kit->rules, .now = kit_now, .plan = kit_plan, .read = kit_read, .leads = kit_leads};
}

static const pageblocks_words *kit_know_words_of(const char *block) {
    if (strcmp(block, "articles") == 0) return face_words_articles;
    if (strcmp(block, "must_read") == 0) return face_words_must_read;
    if (strcmp(block, "waits") == 0) return face_words_waits;
    if (face_money_words_of(block) != NULL) return face_money_words_of(block);
    return strcmp(block, "article") == 0 ? face_words_article : face_posts_words_of(block, false);
}

static const pageblocks_words *kit_list_words_of(const char *block) {
    if (strcmp(block, "coming") == 0) return face_words_coming;
    if (strcmp(block, "next_nights") == 0) return face_words_coming_later;
    return strcmp(block, "earlier_nights") == 0 ? face_words_earlier : NULL;
}

static const pageblocks_words *kit_words_of(const char *block) {
    if (kit_know_words_of(block) != NULL) return kit_know_words_of(block);
    if (strcmp(block, "links") == 0) return NULL;
    if (strcmp(block, "categories") == 0) return face_words_categories;
    if (strcmp(block, "products") == 0) return face_words_products;
    if (strcmp(block, "product") == 0) return face_words_product;
    if (strcmp(block, "till_changes") == 0) return face_words_till_changes;
    if (kit_list_words_of(block) != NULL) return kit_list_words_of(block);
    return strcmp(block, "my_shifts") == 0 || strcmp(block, "next_shift") == 0 ? face_words_my_shifts : face_words_night;
}

void face_day_kit_block(face_day_kit *kit, const char *block) {
    static pageblocks_part parts[DAY_KIT_BLOCKS];
    static const char *const keys[DAY_KIT_BLOCKS] = {"b1", "b2", "b3", "b4"};
    core_arena_t arena;
    const screenblock_row *row = face_day_kit_row(block);
    const screenblock_drawn *drawn = face_day_kit_drawn(block);
    uint32_t place = kit->block_count;
    if (place == DAY_KIT_BLOCKS || row == NULL || drawn == NULL || !core_arena_init(&arena, kit_arena, sizeof kit_arena)) return;
    parts[place] = (pageblocks_part){.drawn = drawn, .words = kit_words_of(block), .settings = row->settings,
                                     .setting_count = row->setting_count};
    (void)pageblocks_bind(&kit->bounds[place], &parts[place], &club_documents, &arena);
    kit->blocks[place] = (pageblocks_block){.key = core_str_from_cstr(keys[place]), .title = core_str_from_cstr(row->title),
                                            .self_titled = row->self_titled, .quiet = row->quiet,
                                            .card = row->card, .beside = row->beside, .aside = row->aside};
    kit->block_count++;
}

bool face_day_kit_bound(const face_day_kit *kit) {
    for (uint32_t index = 0; index < kit->block_count; index++) {
        if (kit->bounds[index].part == NULL) return false;
    }
    return kit->block_count > 0;
}

face_day_kit *face_day_kit_begin(const char *block) {
    face_day_kit *kit = &kit_one;
    memset(kit, 0, sizeof *kit);
    kit->stage = face_day_stage_begin();
    kit->person = (may_person){.person = STAGE_ANNA, .flags = MAY_IS_ACTIVE};
    kit->ask = (pageblocks_ask){.asking = &kit->asking, .address = core_str_from_cstr("/"), .now_utc = face_day_stage_utc("2027-01-15", 22), .wide = 390};
    kit->asking = (may_asking){.person = &kit->person, .now_s = kit->ask.now_utc, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    kit->night = core_str_from_cstr("2027-01-15");
    kit->nights = 14;
    kit->closed_page = "";
    kit->thing = "";
    kit->rows = "5";
    kit->later = "0";
    kit_rules(kit);
    kit->words = face_words_my_shifts[0];
    face_day_kit_block(kit, block);
    return kit;
}

void face_day_kit_all_links(face_day_kit *kit) {
    for (uint32_t index = 0; index < club_documents.link_count; index++) {
        kit->links[index] = (blockpage_link){.name = core_str_from_cstr(club_documents.links[index]),
                                             .address = core_str_from_cstr("https://club.example/outside")};
    }
    kit->link_count = club_documents.link_count;
}

static bool kit_head(face_day_kit *kit) {
    int32_t day = 0;
    memset(kit->title, 0, sizeof kit->title);
    memset(kit->clock, 0, sizeof kit->clock);
    if (!eutime_day_from_text(kit->night, &day)) return false;
    return words_long_day_text(day, kit->title, sizeof kit->title) > 0 &&
           words_clock_text(kit->ask.now_utc, VENUE_CALENDAR_UTC_OFFSET_S, kit->clock, sizeof kit->clock) > 0;
}

static bool kit_words(face_day_kit *kit) {
    const face_day_from from = {.context = kit->stage, .state = face_day_stage_state, .scratch = &kit_scratch};
    const face_day_ask day = {.now_utc = kit->ask.now_utc, .person = kit->person.person};
    core_buf_t days;
    core_buf_t calm;
    memset(kit->days, 0, sizeof kit->days);
    memset(kit->calm, 0, sizeof kit->calm);
    if (!core_buf_init(&days, kit->days, sizeof kit->days - 1) || !core_buf_init(&calm, kit->calm, sizeof kit->calm - 1)) return false;
    core_buf_put_u64(&days, kit->nights);
    kit->words.calm = kit->calm;
    return face_day_no_shift(kit->nights, kit->tonight_drawn && face_day_works_tonight(&from, &day), &calm);
}

bool face_day_kit_run(face_day_kit *kit) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    core_buf_t lines;
    memset(kit_lines, 0, sizeof kit_lines);
    if (!kit_words(kit) || !kit_head(kit)) return false;
    if (!core_buf_init(&lines, kit_lines, sizeof kit_lines) || !pageblocks_open(&kit_look, kit_arena, sizeof kit_arena)) return false;
    if (!pageblocks_begin(&kit_look, &kit->ask, &kit->asks)) return false;
    for (uint32_t step = 0; step < DAY_KIT_STEPS && turn == PAGEBLOCKS_MORE; step++) turn = pageblocks_step(&kit_look, &lines);
    pageblocks_drop(&kit_look);
    return turn == PAGEBLOCKS_DONE;
}

const char *face_day_kit_lines(void) {
    return kit_lines;
}

bool face_day_kit_says(const char *words) {
    return strstr(kit_lines, words) != NULL;
}

bool face_day_kit_sound(const face_day_kit *kit) {
    return face_day_kit_bound(kit) && strlen(kit_lines) > 0 && !face_day_kit_says("(not readable)") && !face_day_kit_says("cannot be shown");
}

uint32_t face_day_kit_count(const char *words) {
    uint32_t count = 0;
    for (const char *place = strstr(kit_lines, words); place != NULL; place = strstr(place + 1, words)) count++;
    return count;
}
