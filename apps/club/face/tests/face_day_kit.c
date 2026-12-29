#include "apps/club/face/tests/face_day_kit.h"

#include <string.h>

#include "apps/club/face/face_collect_posts.h"
#include "apps/club/face/face_day_words.h"
#include "apps/club/face/face_posts_words.h"
#include "apps/club/face/tests/face_money_stage.h"
#include "apps/club/face/tests/face_posts_stage.h"
#include "apps/club/screens/clubd_program.h"
#include "apps/club/screens/clubd_screens.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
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

static const screenfile_block *kit_block(const screenfile_desk *desk, const char *block, uint32_t form) {
    screenfile_ask ask = {.name = core_str_from_cstr(block), .form = form};
    if (!clubd_screens_standard(SCREENBOOK_BLOCK, ask.name, &ask.text)) return NULL;
    ask.number = clubd_screens_standard_number(SCREENBOOK_BLOCK, ask.name);
    return screenfile_block_read(desk, &ask);
}

const screenfile_block *face_day_kit_read(const char *block, uint32_t form) {
    static screenfile_desk desk;
    static core_arena_t room;
    static core_arena_t scratch;
    clubd_screens_desk(&desk, &room, &scratch);
    return kit_block(&desk, block, form);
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

static const pageblocks_words *kit_own_words(const face_day_kit *kit, const char *name) {
    if (strcmp(name, "my_shifts") == 0) return &kit->words;
    if (strcmp(name, "coming") == 0 && kit->later[0] == '1') return face_words_coming_later;
    return kit_posts_words(kit, name);
}

static bool kit_plan_block(const face_day_kit *kit, uint32_t index, uint32_t wide, pageblocks_plan *plan) {
    static const char *const keys[DAY_KIT_BLOCKS] = {"b1", "b2", "b3", "b4"};
    const screenfile_desk desk = {.program = clubd_program(), .room = plan->room, .scratch = plan->scratch};
    uint32_t form = wide < BLOCKPAGE_NARROW_BELOW ? SCREENFILE_NARROW : SCREENFILE_WIDE;
    const screenfile_block *found = kit_block(&desk, kit->names[index], kit->may_press ? form | SCREENFILE_PRESSED : form);
    pageblocks_block *block = &plan->blocks[index];
    if (found == NULL) return false;
    *block = (pageblocks_block){.bound = &found->bound, .words = kit_own_words(kit, kit->names[index]), .key = core_str_from_cstr(keys[index]),
                                .title = core_str_from_cstr(found->row.title), .self_titled = found->row.self_titled, .quiet = found->row.quiet,
                                .card = found->row.card, .beside = found->row.beside, .aside = found->row.aside};
    block->values[0] = (pageblocks_value){.name = core_str_from_cstr("days"), .value = core_str_from_cstr(kit->days)};
    block->values[1] = (pageblocks_value){.name = core_str_from_cstr("rows"), .value = core_str_from_cstr(kit->rows)};
    block->values[2] = (pageblocks_value){.name = core_str_from_cstr("later"), .value = core_str_from_cstr(kit->later)};
    block->value_count = 3;
    return true;
}

static pageblocks_found kit_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    const face_day_kit *kit = context;
    if (address == NULL || ask->asking->person == NULL) return PAGEBLOCKS_NO_PAGE;
    plan->page = (blockpage_page){.title = core_str_from_cstr(kit->title), .as_of = core_str_from_cstr(kit->clock),
                                  .person = core_str_from_cstr("Anna Example"), .owners = core_str_from_cstr("Clara Example"), .next_answered = true,
                                  .links = kit->links, .link_count = kit->link_count};
    for (uint32_t index = 0; index < kit->block_count; index++) {
        if (!kit_plan_block(kit, index, ask->wide, plan)) return PAGEBLOCKS_NO_PAGE;
    }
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

void face_day_kit_block(face_day_kit *kit, const char *block) {
    if (kit->block_count == DAY_KIT_BLOCKS) return;
    kit->names[kit->block_count] = block;
    kit->block_count++;
}

bool face_day_kit_bound(const face_day_kit *kit) {
    for (uint32_t index = 0; index < kit->block_count; index++) {
        if (face_day_kit_read(kit->names[index], SCREENFILE_WIDE) == NULL) return false;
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
