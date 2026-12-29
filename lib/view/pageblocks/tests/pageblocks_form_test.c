#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/facelist/face_list.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

enum { FORM_CASES = 4, FORM_FILL = 0x2a };

static const char *const form_also[] = {"id"};

typedef struct form_seen {
    uint32_t asked;
    uint32_t room;
    uint32_t classes_left_out;
    bool forgets;
    bool refuses;
    uint8_t cut;
    uint8_t filled;
    char key[BLOCKPAGE_KEY + 1];
} form_seen;

static form_seen form_all;
static uint32_t form_rooms[FORM_CASES];
static face_source form_sources[1];
static screenblock_drawn form_drawn;
static pageblocks_part form_part;

static bool form_write(void *context, const pageblocks_ask *ask, const pageblocks_form *form, core_buf_t *out) {
    const blocks_kit *kit = context;
    const face_source *source = &form->part->drawn->sources[0];
    face_list_ask list = {.table = source->look->thing, .rows = 5, .room = form->room, .opens = "open",
                          .classes_left_out = form_all.forgets ? 0 : form->classes_left_out};
    if (form_all.asked < FORM_CASES) form_rooms[form_all.asked] = form->room;
    form_all.asked++;
    form_all.room = form->room;
    form_all.classes_left_out = form->classes_left_out;
    memcpy(form_all.key, form->key.ptr, form->key.len);
    form_all.key[form->key.len] = '\0';
    list.name = core_str_from_cstr(source->name);
    list.read = core_str_from_cstr(source->look->read);
    list.title = core_str_from_cstr("Loans");
    list.icon = core_str_from_cstr("home");
    list.arguments = core_str_from_cstr("{\"night\":{\"param\":\"night\"}}");
    if (form_all.refuses || ask->asking->person->person != kit->person.person) return false;
    if (face_list_write(&list, out) != FACE_LIST_MADE) return false;
    core_buf_truncate(out, core_buf_len(out) - form_all.cut);
    for (uint32_t index = 0; index < form_all.filled; index++) core_buf_put_char(out, '\0');
    return true;
}

static blocks_kit *form_page(uint32_t wide) {
    blocks_kit *kit = blocks_kit_begin();
    const pageblocks_part *known = blocks_kit_part(PART_LOANS);
    memset(&form_all, 0, sizeof form_all);
    form_sources[0] = known->drawn->sources[0];
    form_sources[0].also = form_also;
    form_sources[0].also_count = 1;
    form_drawn = *known->drawn;
    form_drawn.sources = form_sources;
    form_drawn.document = NULL;
    form_part = *known;
    form_part.drawn = &form_drawn;
    blocks_kit_block(kit, PART_LOANS);
    kit->blocks[0].bound = NULL;
    kit->blocks[0].part = &form_part;
    kit->reads[BLOCKS_LOANS].leads = "night:2025-12-31";
    kit->asks.document = form_write;
    kit->ask.wide = wide;
    return kit;
}

static bool form_quiet(void) {
    return !blocks_kit_says("Fee") && !blocks_kit_says("fee") && !blocks_kit_says("access");
}

static bool form_says_all(const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (!blocks_kit_says(words[index])) return false;
    }
    return blocks_kit_sound();
}

static void t_a_list_with_links_is_drawn(ctest_t *test) {
    static const char *const words[] = {"{\"id\":\"b1__row\",\"component\":\"Button\"", "\"to\":{\"@path\":\"open\"}", "arrowForward",
                                        "\"Fee\"", "\"fee\":", "\"Lantern Book\""};
    blocks_kit *kit = form_page(900);
    blocks_kit_give(kit, BLOCKS_MONEY);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, form_says_all(words, sizeof words / sizeof words[0]));
    CHECK_EQ_U64(test, blocks_kit_count("\"open\":\"/night/2025-12-31\""), 2);
    CHECK_EQ_U64(test, kit->led, 1);
}

static void t_a_list_that_leads_to_a_closed_page_is_words(ctest_t *test) {
    blocks_kit *kit = form_page(900);
    kit->closed = "/night/{night}";
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_sound() && blocks_kit_says("\"Lantern Book\"") && !blocks_kit_says("arrowForward"));
    CHECK(test, blocks_kit_says("{\"id\":\"b1__row\",\"component\":\"Column\"") && !blocks_kit_says("/night/") && form_quiet());
    CHECK_EQ_U64(test, kit->led, 1);
}

static void t_a_class_left_out_leaves_no_trace(ctest_t *test) {
    blocks_kit *kit = form_page(900);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"Lantern Book\"") && form_quiet());
    CHECK_EQ_U64(test, form_all.classes_left_out, UINT32_C(1) << ROWS_CLASS_MONEY | UINT32_C(1) << ROWS_CLASS_GUEST);
    kit = form_page(900);
    form_all.forgets = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("\"Lantern Book\"") && form_quiet());
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 0);
}

static void t_a_document_is_asked_for_once_with_the_room(ctest_t *test) {
    static const struct {
        uint32_t wide;
        uint32_t room;
        bool labels;
        uint8_t reserved[3];
    } rooms[FORM_CASES] = {{.wide = 390, .room = 360}, {.wide = 599, .room = 560}, {.wide = 600, .room = 600, .labels = true},
                             {.wide = 1280, .room = 720, .labels = true}};
    for (uint32_t index = 0; index < FORM_CASES; index++) {
        blocks_kit *kit = form_page(rooms[index].wide);
        CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
        CHECK_EQ_U64(test, form_all.asked, 1);
        CHECK_EQ_U64(test, form_all.room, rooms[index].room);
        CHECK_EQ_STR(test, form_all.key, "b1");
        CHECK(test, blocks_kit_says("\"Book\"") == rooms[index].labels && blocks_kit_says("\"Lantern Book\""));
    }
}

static void t_a_block_in_the_narrow_column_takes_its_narrow_form(ctest_t *test) {
    blocks_kit *kit = form_page(1200);
    kit->block_count = 2;
    kit->blocks[1] = kit->blocks[0];
    kit->blocks[1].key = core_str_from_cstr("b2");
    kit->blocks[1].aside = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, form_all.asked, 2);
    CHECK_EQ_U64(test, form_rooms[0], 600);
    CHECK_EQ_U64(test, form_rooms[1], 280);
    CHECK_EQ_U64(test, blocks_kit_count("\"Book\""), 1);
    CHECK(test, blocks_kit_says("\"b1\"") && blocks_kit_says("\"b2\""));
}

static void t_two_blocks_of_one_part_have_a_form_each(ctest_t *test) {
    blocks_kit *kit = form_page(900);
    kit->blocks[1] = kit->blocks[0];
    kit->blocks[1].key = core_str_from_cstr("b2");
    kit->block_count = 2;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, form_all.asked, 2);
    CHECK_EQ_STR(test, form_all.key, "b2");
    CHECK(test, blocks_kit_says("\"b1__row\"") && blocks_kit_says("\"b2__row\""));
}

static pageblocks_turn form_steps(blocks_kit *kit, pageblocks_turn turn, uint32_t most) {
    for (uint32_t step = 0; step < most && turn == PAGEBLOCKS_MORE; step++) turn = blocks_kit_step(kit);
    return turn;
}

static void t_rights_that_change_bring_a_new_form(ctest_t *test) {
    for (uint32_t steps = 1; steps < 4; steps++) {
        blocks_kit *kit = form_page(900);
        blocks_kit_give(kit, BLOCKS_MONEY);
        CHECK(test, blocks_kit_start(kit));
        CHECK_EQ_U64(test, form_steps(kit, PAGEBLOCKS_MORE, steps), PAGEBLOCKS_MORE);
        CHECK_EQ_U64(test, form_all.asked, 1);
        kit->person.count = 0;
        CHECK_EQ_U64(test, form_steps(kit, PAGEBLOCKS_MORE, BLOCKS_STEPS_MAX), PAGEBLOCKS_DONE);
        CHECK(test, form_all.asked == 2 && blocks_kit_says("\"Lantern Book\"") && form_quiet());
    }
}

static void form_fails(ctest_t *test, blocks_kit *kit) {
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_sound() && !blocks_kit_says("\"Lantern Book\"") && blocks_kit_says("Winter Hours"));
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 0);
}

static blocks_kit *form_beside(void) {
    blocks_kit *kit = form_page(900);
    kit->block_count = 1;
    blocks_kit_block(kit, PART_TEAM);
    return kit;
}

static void t_a_document_that_does_not_come_fails_its_block(ctest_t *test) {
    blocks_kit *kit = form_beside();
    form_all.refuses = true;
    form_fails(test, kit);
    kit = form_beside();
    form_all.cut = 1;
    form_fails(test, kit);
    kit = form_beside();
    form_all.filled = 1;
    form_fails(test, kit);
    kit = form_beside();
    kit->asks.document = NULL;
    form_fails(test, kit);
    kit = form_beside();
    form_part.drawn = NULL;
    form_fails(test, kit);
}

static bool form_long(void *context, const pageblocks_ask *ask, const pageblocks_form *form, core_buf_t *out) {
    (void)context;
    if (ask->asking == NULL || form->part == NULL) return false;
    for (uint32_t index = 0; index <= PAGEBLOCKS_DOCUMENT_BYTES - form_all.cut; index++) core_buf_put_char(out, FORM_FILL);
    form_all.asked = core_buf_overflow(out) ? 0 : core_buf_len(out) & UINT32_MAX;
    return true;
}

static void t_a_document_has_4096_bytes_at_most(ctest_t *test) {
    blocks_kit *kit = form_beside();
    kit->asks.document = form_long;
    form_all.cut = 1;
    form_fails(test, kit);
    CHECK_EQ_U64(test, form_all.asked, 4096);
    kit = form_beside();
    kit->asks.document = form_long;
    form_fails(test, kit);
}

CTEST_SUITE("pageblocks_form", {"a_list_with_links_is_drawn", t_a_list_with_links_is_drawn},
            {"a_list_that_leads_to_a_closed_page_is_words", t_a_list_that_leads_to_a_closed_page_is_words},
            {"a_class_left_out_leaves_no_trace", t_a_class_left_out_leaves_no_trace},
            {"a_document_is_asked_for_once_with_the_room", t_a_document_is_asked_for_once_with_the_room},
            {"a_block_in_the_narrow_column_takes_its_narrow_form", t_a_block_in_the_narrow_column_takes_its_narrow_form},
            {"two_blocks_of_one_part_have_a_form_each", t_two_blocks_of_one_part_have_a_form_each},
            {"rights_that_change_bring_a_new_form", t_rights_that_change_bring_a_new_form},
            {"a_document_that_does_not_come_fails_its_block", t_a_document_that_does_not_come_fails_its_block},
            {"a_document_has_4096_bytes_at_most", t_a_document_has_4096_bytes_at_most})
