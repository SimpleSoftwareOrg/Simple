#include "lib/view/screenfile/tests/screenfile_kit.h"

#include <string.h>

#include "lib/view/pageblocks/tests/pageblocks_kit.h"

enum { KIT_TEXT_BYTES = SCREENFILE_TEXT_BYTES + 64, KIT_READS = 3 };

const char file_kit_block[] =
    "{\"name\":\"loans\",\"title\":\"Loans\",\"says\":\"Which books are out.\",\"need\":[\"basic\"],\"card\":true,\"icon\":\"home\","
    "\"settings\":[{\"key\":\"many\",\"title\":\"How many\",\"counts\":\"books\",\"first\":\"5\",\"least\":1,\"most\":9}],"
    "\"sources\":[{\"name\":\"loans\",\"read\":\"library.loans\",\"also\":[\"id\"]}],"
    "\"document\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/loans/rows\",\"componentId\":\"loan\"}},"
    "{\"id\":\"loan\",\"component\":\"Row\",\"children\":[\"book\",\"day\"]},"
    "{\"id\":\"book\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},"
    "{\"id\":\"day\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"day\"}}],"
    "\"narrow\":[{\"id\":\"loan\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}]}";
const char file_kit_page[] =
    "{\"name\":\"shelf\",\"title\":\"The shelf\",\"short_title\":\"Shelf\",\"address\":\"/shelf\",\"says\":\"What is here\",\"need\":[\"basic\"],"
    "\"menu\":{\"place\":3,\"icon\":\"home\"},\"blocks\":[{\"block\":\"loans\",\"width\":\"half\",\"settings\":{\"many\":\"7\"}},"
    "{\"block\":\"days\",\"title\":\"This week\",\"self_titled\":true,\"counts\":true}]}";

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char kit_room_bytes[FILE_KIT_ROOM_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char kit_scratch_bytes[SCREENFILE_SCRATCH_BYTES];
static char kit_text[KIT_TEXT_BYTES];
static char kit_words[SCREENFILE_WHY_BYTES + 1];
static core_arena_t kit_room;
static core_arena_t kit_scratch;
static core_buf_t kit_why;
static screenfile_desk kit_desk;

static const screenfile_program *kit_program(void) {
    static const may_area area = {.number = FILE_KIT_AREA, .name = "money", .says = "Money", .no_see = "No money.", .no_change = "No money."};
    static const may_areas areas = {.rows = &area, .count = 1};
    static const char *const reads[KIT_READS] = {"library.loans", "library.days", "library.case"};
    static const face_look *looks[KIT_READS];
    static screenblock_need classes[SCREENBLOCK_CLASSES];
    static screenblock_read_need needs[KIT_READS];
    static screenblock_rights rights = {.reads = needs, .classes = classes, .read_count = KIT_READS, .class_count = SCREENBLOCK_CLASSES};
    static screenfile_program program = {.looks = looks, .areas = &areas, .documents = &blocks_kit_documents, .rights = &rights, .look_count = KIT_READS};
    const screenblock_need basic = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    const screenblock_need money = {.kind = SCREENBLOCK_AREA, .rule = SCREENBLOCK_ALL, .term_count = 1,
                                    .terms = {{.area = FILE_KIT_AREA, .level = SCREENBLOCK_SEE}}};
    looks[0] = blocks_kit_part(PART_LOANS)->drawn->sources[0].look;
    looks[1] = blocks_kit_part(PART_BOTH)->drawn->sources[1].look;
    looks[2] = blocks_kit_part(PART_CASE)->drawn->sources[0].look;
    for (uint32_t index = 0; index < SCREENBLOCK_CLASSES; index++) classes[index] = basic;
    classes[ROWS_CLASS_MONEY - 1] = money;
    for (uint32_t index = 0; index < KIT_READS; index++) needs[index] = (screenblock_read_need){.read = reads[index], .need = index == 2 ? money : basic};
    return &program;
}

screenfile_desk *file_kit_begin(size_t room) {
    memset(kit_words, 0, sizeof kit_words);
    if (!core_buf_init(&kit_why, kit_words, sizeof kit_words - 1)) return NULL;
    if (!core_arena_init(&kit_room, kit_room_bytes, room) || !core_arena_init(&kit_scratch, kit_scratch_bytes, sizeof kit_scratch_bytes)) return NULL;
    kit_desk = (screenfile_desk){.program = kit_program(), .room = &kit_room, .scratch = &kit_scratch, .why = &kit_why};
    return &kit_desk;
}

const char *file_kit_said(void) {
    return kit_words;
}

static const char *kit_verdict(bool good) {
    if (core_arena_mark(&kit_scratch) != 0) return "scratch is not given back";
    if (good && kit_words[0] != '\0') return "words without a fault";
    return good || kit_words[0] != '\0' ? kit_words : "a fault without words";
}

const char *file_kit_check(const char *name, core_str_t text) {
    const screenfile_desk *desk = file_kit_begin(FILE_KIT_ROOM_BYTES);
    bool good = screenfile_block_check(desk, &(screenfile_ask){.name = core_str_from_cstr(name), .text = text});
    return core_arena_mark(&kit_room) != 0 ? "room is not given back" : kit_verdict(good);
}

const char *file_kit_page_check(const char *name, core_str_t text) {
    const screenfile_desk *desk = file_kit_begin(FILE_KIT_ROOM_BYTES);
    const screenfile_page *page = screenfile_page_read(desk, &(screenfile_ask){.name = core_str_from_cstr(name), .text = text});
    if (page == NULL && core_arena_mark(&kit_room) != 0) return "room is not given back";
    return kit_verdict(page != NULL);
}

core_str_t file_kit_changed(const char *whole, const char *from, const char *into) {
    core_buf_t out;
    core_str_t before = {0};
    core_str_t after = {0};
    if (!core_buf_init(&out, kit_text, sizeof kit_text)) return (core_str_t){0};
    if (!core_str_split_once(core_str_from_cstr(whole), core_str_from_cstr(from), &before, &after)) return (core_str_t){0};
    core_buf_put_str(&out, before);
    core_buf_put_str(&out, core_str_from_cstr(into));
    core_buf_put_str(&out, after);
    return core_buf_overflow(&out) ? (core_str_t){0} : core_buf_str(&out);
}
