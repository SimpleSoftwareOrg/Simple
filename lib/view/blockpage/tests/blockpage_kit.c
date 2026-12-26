#include "lib/view/blockpage/tests/blockpage_kit.h"

#include <string.h>

#include "lib/view/screendoc/tests/screendoc_kit.h"
#include "lib/view/screenframe/tests/screenframe_page_kit.h"

enum { KIT_SCRATCH = 1048576, KIT_READ = 8388608, KIT_DOCUMENT = 16384, KIT_LINE = 65536, KIT_WORDS = 2048, KIT_CLOSES = 32, KIT_KEYS = 8 };

const char blockpage_kit_one[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"list\"]},"
    "{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/none\",\"componentId\":\"calm_t\"}},"
    "{\"id\":\"calm_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},"
    "{\"id\":\"night\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}";
const char blockpage_kit_two[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\",\"others\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},"
    "{\"id\":\"night\",\"component\":\"Card\",\"child\":\"night_t\"},"
    "{\"id\":\"night_t\",\"component\":\"Text\",\"juiVerbatim\":true,"
    "\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${title}, ${day_words}\"}}},"
    "{\"id\":\"others\",\"component\":\"Column\",\"children\":{\"path\":\"/shifts/rows\",\"componentId\":\"shift\"}},"
    "{\"id\":\"shift\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"position\"}}";
static const char kit_unit[] = "{\"id\":\"n#\",\"title\":\"Night #\",\"day_words\":\"Friday\",\"time_words\":\"21:00\",\"position\":\"Host\"}";

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char kit_scratch_bytes[KIT_SCRATCH];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char kit_read_bytes[KIT_READ];
static core_arena_t kit_read_arena;
static char kit_first[KIT_DOCUMENT];
static char kit_second[KIT_DOCUMENT];
static char kit_lines[BLOCKPAGE_BUFFER_BYTES];
static screenframe_source kit_sources[SCREENDOC_SOURCES_MAX];
static blockpage kit_built;
static blockpage_kit kit_all;

static core_str_t kit_str(const char *words) {
    return core_str_from_cstr(words);
}

static void kit_document(char *into, const char *sources, const char *parts) {
    const char *made = screendoc_kit_small(sources, parts);
    if (strlen(made) < KIT_DOCUMENT) memcpy(into, made, strlen(made) + 1);
}

blockpage_kit *blockpage_kit_begin(uint32_t blocks) {
    static const char *const keys[BLOCKPAGE_KIT_BLOCKS] = {"b1", "b2", "b3", "b4", "b5", "b6", "b7", "b8", "b9", "b10", "b11", "b12", "b13"};
    kit_document(kit_first, "\"nights\":{\"read\":\"diary.upcoming\"}", blockpage_kit_one);
    kit_document(kit_second, "\"nights\":{\"read\":\"diary.upcoming\"},\"shifts\":{\"read\":\"rota.mine\"}", blockpage_kit_two);
    memset(&kit_all, 0, sizeof kit_all);
    kit_all.page = (blockpage_page){.title = kit_str("Tonight"), .route = kit_str("/"), .person = kit_str("Ash"), .owners = kit_str("Linden"),
                                    .entries = kit_all.entries, .notes = kit_all.notes, .block_count = blocks, .next_answered = true};
    kit_all.unit = kit_unit;
    kit_all.count = 2;
    kit_all.changed = BLOCKPAGE_KIT_BLOCKS;
    kit_all.rows = (screenframe_source){.name = kit_str("The nights"), .area = kit_str("the calendar"), .calm = kit_str("No night."),
                                        .one = kit_str("night"), .many = kit_str("nights"), .state = SCREENFRAME_ROWS};
    for (uint32_t index = 0; index < BLOCKPAGE_KIT_BLOCKS; index++) {
        kit_all.blocks[index] = (blockpage_block){.key = kit_str(keys[index]), .title = kit_str("Coming nights")};
        kit_all.documents[index] = index % 3 == 1 ? kit_second : kit_first;
    }
    return &kit_all;
}

blockpage *blockpage_kit_build(void) {
    return &kit_built;
}

static const json_value_t *kit_rows(const blockpage_kit *kit, uint32_t index) {
    if (kit->units[index] == NULL) return page_kit_rows(kit->unit, 0, kit->count);
    return page_kit_rows(kit->units[index], 0, kit->counts[index]);
}

static void kit_block(blockpage_kit *kit, uint32_t index, blockpage_block *block) {
    page_kit *rows = page_kit_begin(kit->documents[index]);
    *block = kit->blocks[index];
    if (rows == NULL) return;
    block->doc = screendoc_kit_read();
    block->source_count += block->doc->source_count;
    block->sources = kit_sources;
    for (uint32_t source = 0; source < SCREENDOC_SOURCES_MAX; source++) {
        kit_sources[source] = kit->rows;
        if (kit->changed != BLOCKPAGE_KIT_BLOCKS && kit->changed != index) {
            kit_sources[source].state = SCREENFRAME_ROWS;
            kit_sources[source].before = 0;
        }
        if ((kit->denied >> index & 1) == 1) kit_sources[source].state = SCREENFRAME_DENIED;
        if (kit_sources[source].state != SCREENFRAME_NONE) kit_sources[source].rows = kit_rows(kit, index);
    }
}

bool blockpage_kit_put(blockpage_kit *kit, uint32_t index) {
    core_arena_t scratch;
    blockpage_block block;
    core_arena_init(&scratch, kit_scratch_bytes, sizeof kit_scratch_bytes);
    kit_block(kit, index < BLOCKPAGE_KIT_BLOCKS ? index : 0, &block);
    kit->puts++;
    return blockpage_put(&kit_built, index, &block, &scratch) && core_arena_used(&scratch) == 0;
}

static bool kit_named_once(const blockpage_kit *kit, core_str_t name) {
    uint32_t found = 0;
    for (size_t index = 0; index < json_len(kit->parts); index++) {
        core_str_t other = {0};
        json_get_str(json_obj_get(json_at(kit->parts, index), kit_str("id")), &other);
        if (core_str_eq(other, name)) found++;
    }
    return found == 1;
}

static bool kit_letters(core_str_t name) {
    for (size_t place = 0; place < name.len; place++) {
        unsigned char letter = (unsigned char)name.ptr[place];
        bool digit = place > 0 && letter >= '0' && letter <= '9';
        if (letter != '_' && !digit && !(letter >= 'a' && letter <= 'z')) return false;
    }
    return name.len > 0;
}

static bool kit_points(const blockpage_kit *kit, const json_value_t *given) {
    core_str_t name = {0};
    return given == NULL || (json_get_str(given, &name) && kit_letters(name) && kit_named_once(kit, name));
}

static bool kit_whole(const blockpage_kit *kit) {
    for (size_t index = 0; index < json_len(kit->parts); index++) {
        const json_value_t *part = json_at(kit->parts, index);
        const json_value_t *children = json_obj_get(part, kit_str("children"));
        if (json_obj_get(part, kit_str("id")) == NULL || !kit_points(kit, json_obj_get(part, kit_str("id")))) return false;
        if (!kit_points(kit, json_obj_get(part, kit_str("child")))) return false;
        if (json_type(children) == JSON_OBJECT && !kit_points(kit, json_obj_get(children, kit_str("componentId")))) return false;
        for (size_t child = 0; json_type(children) == JSON_ARRAY && child < json_len(children); child++) {
            if (!kit_points(kit, json_at(children, child))) return false;
        }
    }
    return json_len(kit->parts) > 0;
}

static bool kit_weighed(const blockpage_kit *kit) {
    const screenframe_held *room = &kit_built.room;
    return room->components == kit->room.components && room->values == kit->room.values && room->bytes == kit->room.bytes &&
           room->kept == kit->room.weight.kept;
}

static bool kit_read(blockpage_kit *kit) {
    const json_value_t *line = NULL;
    size_t bytes = strlen(kit_lines);
    const char *first = strstr(kit_lines, "{\"version\":\"1.0\",\"createSurface\"");
    core_arena_init(&kit_read_arena, kit_read_bytes, sizeof kit_read_bytes);
    kit->lines = kit_lines;
    if (first == NULL) return screenframe_room_refresh(&kit->room, kit_str(kit_lines), &kit_read_arena);
    if (!screenframe_room_of(&kit->room, kit_str(kit_lines), &kit_read_arena) || !screenframe_room_enough(&kit->room)) return false;
    if (!screenframe_room_at_once(&kit->room)) return false;
    const char *end = strchr(first, '\n');
    if (end == NULL || bytes > BLOCKPAGE_TEXT_BYTES) return false;
    core_str_t text = {.ptr = first, .len = (size_t)(end - first)};
    if (json_parse(&kit_read_arena, text, NULL, &line, NULL) != JSON_OK) return false;
    kit->data = json_obj_get(json_obj_get(line, kit_str("createSurface")), kit_str("dataModel"));
    kit->parts = json_obj_get(json_obj_get(line, kit_str("createSurface")), kit_str("components"));
    return kit_weighed(kit) && kit_whole(kit);
}

bool blockpage_kit_close(blockpage_kit *kit) {
    core_arena_t scratch;
    core_buf_t lines;
    core_arena_init(&scratch, kit_scratch_bytes, sizeof kit_scratch_bytes);
    core_buf_init(&lines, kit_lines, sizeof kit_lines);
    kit->data = NULL;
    kit->parts = NULL;
    kit->end = blockpage_close(&kit_built, &lines, &scratch);
    if (core_arena_used(&scratch) != 0) return false;
    return kit->end.verdict == BLOCKPAGE_FITS ? kit_read(kit) : core_buf_len(&lines) == 0;
}

bool blockpage_kit_write(blockpage_kit *kit) {
    uint32_t from = 0;
    if (!blockpage_open(&kit_built, &kit->page)) return false;
    for (uint32_t turn = 0; turn < KIT_CLOSES; turn++) {
        for (uint32_t index = from; index < kit->page.block_count; index++) {
            if (!blockpage_kit_put(kit, index)) return false;
        }
        if (!blockpage_kit_close(kit)) return false;
        if (kit->end.verdict == BLOCKPAGE_FITS) return true;
        if (kit->end.verdict == BLOCKPAGE_SPOILT) return false;
        kit->turns += kit->end.verdict == BLOCKPAGE_SHORTER ? 1 : 0;
        kit->folds += kit->end.verdict == BLOCKPAGE_FOLD ? 1 : 0;
        from = kit->end.block;
    }
    return false;
}

bool blockpage_kit_finish(blockpage_kit *kit, const char *parts, const char *data, bool foot) {
    core_arena_t scratch;
    blockpage_body body = {.parts = kit_str(parts), .data = kit_str(data), .foot = foot};
    core_arena_init(&scratch, kit_scratch_bytes, sizeof kit_scratch_bytes);
    kit->page.block_count = 0;
    if (!blockpage_open(&kit_built, &kit->page) || !blockpage_finished(&kit_built, &body, &scratch)) return false;
    return core_arena_used(&scratch) == 0 && blockpage_kit_close(kit) && kit->end.verdict == BLOCKPAGE_FITS;
}

const json_value_t *blockpage_kit_part(const blockpage_kit *kit, const char *name) {
    for (size_t index = 0; index < json_len(kit->parts); index++) {
        core_str_t other = {0};
        json_get_str(json_obj_get(json_at(kit->parts, index), kit_str("id")), &other);
        if (core_str_eq(other, kit_str(name))) return json_at(kit->parts, index);
    }
    return NULL;
}

core_str_t blockpage_kit_setting(const blockpage_kit *kit, const char *name, const char *key) {
    core_str_t text = {0};
    json_get_str(json_obj_get(blockpage_kit_part(kit, name), kit_str(key)), &text);
    return text;
}

const json_value_t *blockpage_kit_at(const blockpage_kit *kit, const char *path) {
    const json_value_t *found = kit->data;
    core_str_t rest = kit_str(path);
    for (uint32_t step = 0; step < KIT_KEYS && rest.len > 0; step++) {
        core_str_t key = rest;
        core_str_t after = {0};
        core_str_split_once(rest, kit_str("/"), &key, &after);
        found = json_type(found) == JSON_ARRAY ? json_at(found, (size_t)(unsigned char)key.ptr[0] - '0') : json_obj_get(found, key);
        rest = after;
    }
    return found;
}

static const char *kit_copied(core_str_t text) {
    static char words[2][KIT_WORDS];
    static uint32_t turn;
    turn = 1 - turn;
    size_t bytes = text.len < KIT_WORDS ? text.len : KIT_WORDS - 1;
    if (bytes > 0) memcpy(words[turn], text.ptr, bytes);
    words[turn][bytes] = '\0';
    return words[turn];
}

const char *blockpage_kit_words(const blockpage_kit *kit, const char *path) {
    core_str_t text = {0};
    json_get_str(blockpage_kit_at(kit, path), &text);
    return kit_copied(text);
}

bool blockpage_kit_shows(const blockpage_kit *kit, const char *text) {
    return kit->lines != NULL && strstr(kit->lines, text) != NULL;
}

const char *blockpage_kit_children(const blockpage_kit *kit, const char *name) {
    static char line[KIT_LINE];
    core_buf_t out;
    const json_value_t *children = json_obj_get(blockpage_kit_part(kit, name), kit_str("children"));
    core_buf_init(&out, line, sizeof line);
    for (size_t index = 0; index < json_len(children); index++) {
        core_str_t child = {0};
        json_get_str(json_at(children, index), &child);
        if (index > 0) core_buf_put_char(&out, ' ');
        core_buf_put_str(&out, child);
    }
    return core_buf_cstr(&out);
}

const char *blockpage_kit_stamp(void) {
    static char stamps[KIT_KEYS][BLOCKPAGE_STAMP + 1];
    static uint32_t turn;
    turn = (turn + 1) % KIT_KEYS;
    memcpy(stamps[turn], kit_built.stamp, BLOCKPAGE_STAMP);
    return stamps[turn];
}
