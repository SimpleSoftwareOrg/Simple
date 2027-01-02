#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"
#include "lib/view/screenframe/tests/screenframe_kit.h"

enum { FUZZ_BLOCKS_EDIT = 3, FUZZ_BLOCKS_WAYS = 4, FUZZ_BLOCKS_ARENA = 400000, FUZZ_WHOLE_SHAPE = 9, FUZZ_WHOLE_BODY = 2 };
enum { FUZZ_PARTS = 4, FUZZ_PAGES = 4, FUZZ_WHOLE_NOW = 1766750400, FUZZ_WHOLE_PARSE = 262144 };
enum { FUZZ_HOLDS = 0, FUZZ_ADDRESS, FUZZ_ANSWER, FUZZ_EDITED };

typedef struct fuzz_blocks {
    const uint8_t *data;
    size_t size;
    uint32_t way;
    uint8_t reserved[4];
    pageblocks_asks whole;
} fuzz_blocks;

static void blocks_require(bool good) {
    if (!good) abort();
}

static void blocks_edit(const fuzz_blocks *raw, pageblocks_answer *answer) {
    blocks_require(answer->bytes > 0);
    for (size_t place = 0; place + FUZZ_BLOCKS_EDIT <= raw->size; place += FUZZ_BLOCKS_EDIT) {
        uint32_t target = raw->data[place] | (uint32_t)raw->data[place + 1] << 8u;
        answer->place[target % answer->bytes] = raw->data[place + 2];
    }
}

static pageblocks_found blocks_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    const fuzz_blocks *raw = context;
    return raw->whole.ops->plan(raw->whole.context, address, ask, plan);
}

static bool blocks_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    const fuzz_blocks *raw = context;
    return raw->whole.ops->now(raw->whole.context, ask, moment);
}

static pageblocks_state blocks_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    const fuzz_blocks *raw = context;
    if (raw->way == FUZZ_ANSWER) {
        if (raw->size > 0) memcpy(answer->place, raw->data, raw->size);
        answer->bytes = (uint32_t)raw->size;
        return PAGEBLOCKS_READ;
    }
    pageblocks_state state = raw->whole.ops->read(raw->whole.context, ask, source, answer);
    if (raw->way == FUZZ_EDITED) blocks_edit(raw, answer);
    return state;
}

static void blocks_page(blocks_kit *kit, uint8_t first) {
    static const uint32_t parts[FUZZ_PARTS] = {PART_LOANS, PART_TEAM, PART_ALL, PART_WIDE};
    static const uint8_t pages[FUZZ_PAGES] = {15, 3, 4, 8};
    uint32_t page = first / FUZZ_BLOCKS_WAYS % FUZZ_PAGES;
    for (uint32_t index = 0; index < FUZZ_PARTS; index++) {
        if ((pages[page] >> index & 1) == 1) blocks_kit_block(kit, parts[index]);
    }
    if ((first & 16) != 0 && kit->block_count > 0) {
        kit->blocks[0].card = true;
        kit->blocks[0].leads[0] = core_str_from_cstr("item waits");
        kit->blocks[0].leads[1] = core_str_from_cstr("items wait");
    }
}

static const rows_field fuzz_whole_columns[2] = {
    {.name = "id", .shape = FUZZ_WHOLE_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "body",
     .shape = FUZZ_WHOLE_SHAPE,
     .key = FUZZ_WHOLE_BODY,
     .kind = ROWS_COLUMN_WORDS,
     .rank = 1,
     .class = ROWS_CLASS_OPEN,
     .whole = 1,
     .label = "Body"},
};
static const rows_table fuzz_whole_table = {.columns = fuzz_whole_columns, .shape = FUZZ_WHOLE_SHAPE, .column_count = 2};
static const char *const fuzz_whole_also[] = {"id"};
static const face_look fuzz_whole_face = {.read = "fuzz.whole", .thing = &fuzz_whole_table, .way = FACE_COLLECT, .class = FACE_QUIET};
static const face_source fuzz_whole_src[] = {{.name = "notes", .look = &fuzz_whole_face, .also = fuzz_whole_also, .also_count = 1}};
static const screendoc_read fuzz_whole_reads[] = {{.name = "fuzz.whole", .table = &fuzz_whole_table, .says = "body"}};
static const screendoc_rules fuzz_whole_docs = {.reads = fuzz_whole_reads, .read_count = 1};
static const pageblocks_words fuzz_whole_words[] = {{.name = "Notes", .area = "notes", .calm = "None.", .one = "note", .many = "notes"}};
static const char fuzz_whole_doc[] =
    "{\"surfaceId\":\"notes\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Notes\",\"icon\":\"home\",\"sources\":{\"notes\":{\"read\":\"fuzz.whole\"}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/notes/rows\",\"componentId\":\"b\"}},"
    "{\"id\":\"b\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"body\"}}]}";
static const screenblock_drawn fuzz_whole_drawn = {
    .name = "notes", .document = fuzz_whole_doc, .sources = fuzz_whole_src, .number = 1, .source_count = 1};
static const pageblocks_part fuzz_whole_part = {.drawn = &fuzz_whole_drawn, .words = fuzz_whole_words};
static const pageaddress_row fuzz_whole_addr[] = {{.name = "/", .pattern = "/", .title = "Today", .thing = "today"}};
static const may_area fuzz_whole_area_rows[1] = {{.number = 1, .armed = 1, .name = "s", .says = "S", .no_see = "no", .no_change = "no"}};
static const may_areas fuzz_whole_areas = {.rows = fuzz_whole_area_rows, .count = 1};
static const may_need fuzz_whole_need_rows[1] = {{.action = "fuzz.whole", .kind = MAY_BASIC, .rule = MAY_ALL}};
static const may_need *const fuzz_whole_need_parts[] = {fuzz_whole_need_rows};
static const size_t fuzz_whole_need_counts[] = {1};
static const may_needs fuzz_whole_needs = {
    .parts = fuzz_whole_need_parts, .part_counts = fuzz_whole_need_counts, .part_count = 1, .areas = &fuzz_whole_areas};
static const char *const fuzz_whole_class_words[BLOCKS_CLASS_ROWS] = {"a", "b", "c", "d", "e", "f", "g", "h", "i"};
static screenblock_need fuzz_whole_classes[BLOCKS_CLASS_ROWS];
static pageblocks fuzz_whole_look;
static pageblocks_bound fuzz_whole_bound;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char fuzz_whole_arena[FUZZ_BLOCKS_ARENA];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char fuzz_whole_parse[FUZZ_WHOLE_PARSE];
static char fuzz_whole_lines[PAGEBLOCKS_LINES_BYTES];

typedef struct fuzz_whole_ctx {
    core_str_t body;
    pageblocks_rules rules;
    may_person person;
    may_asking asking;
} fuzz_whole_ctx;

static void fuzz_whole_fill(rows *builder, const void *subject) {
    const core_str_t *body = subject;
    rows_begin(builder, FUZZ_WHOLE_SHAPE);
    rows_unsigned_data(builder, 1, 1);
    rows_text_data(builder, FUZZ_WHOLE_BODY, *body);
}

static bool fuzz_whole_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    const fuzz_whole_ctx *ctx = context;
    if (ask->asking == NULL) return false;
    *moment = (pageblocks_moment){.store = 1, .now_ms = 1, .now_s = ctx->asking.now_s, .person = ctx->person};
    return true;
}

static pageblocks_found fuzz_whole_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    (void)context;
    (void)ask;
    if (address == NULL) return PAGEBLOCKS_NO_PAGE;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Notes"), .person = core_str_from_cstr("Ash"), .owners = core_str_from_cstr("Linden")};
    plan->blocks[0] = (pageblocks_block){.bound = &fuzz_whole_bound, .key = core_str_from_cstr("b1"), .title = core_str_from_cstr("Notes")};
    plan->block_count = 1;
    return PAGEBLOCKS_PAGE;
}

static pageblocks_state fuzz_whole_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    const fuzz_whole_ctx *ctx = context;
    (void)ask;
    rows_reply reply = {.fill = fuzz_whole_fill, .subject = &ctx->body, .table = source->look->thing};
    if (!rows_collect(&reply, answer->place, answer->capacity, &answer->bytes)) return PAGEBLOCKS_FAILED;
    return PAGEBLOCKS_READ;
}

static void fuzz_whole_check_body(core_str_t body) {
    blocks_require(body.len <= PAGEBLOCKS_WHOLE_BYTES);
    blocks_require(memchr(body.ptr, '\r', body.len) == NULL);
    blocks_require(memchr(body.ptr, '\t', body.len) == NULL);
    for (size_t place = 0; place < body.len;) {
        size_t step = json_utf8_seq_len((const unsigned char *)body.ptr + place, body.len - place);
        blocks_require(step > 0);
        place += step;
    }
}

static void fuzz_whole_check_lines(void) {
    core_str_t rest = core_str_from_cstr(fuzz_whole_lines);
    core_str_t line = {0};
    core_arena_t arena;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        const json_value_t *root = NULL;
        blocks_require(core_arena_init(&arena, fuzz_whole_parse, sizeof fuzz_whole_parse));
        blocks_require(json_parse(&arena, line, NULL, (json_output_t){&root, NULL}) == JSON_OK);
        const json_value_t *model = json_obj_get(json_obj_get(root, core_str_from_cstr("createSurface")), core_str_from_cstr("dataModel"));
        const json_value_t *rows = json_obj_get(json_obj_get(json_obj_get(model, core_str_from_cstr("b1")), core_str_from_cstr("notes")),
                                                core_str_from_cstr("rows"));
        core_str_t body = {0};
        if (rows != NULL && json_len(rows) > 0 && json_get_str(json_obj_get(json_at(rows, 0), core_str_from_cstr("body")), &body)) {
            fuzz_whole_check_body(body);
        }
    }
}

static void fuzz_whole_init(void) {
    core_arena_t arena;
    if (fuzz_whole_bound.part != NULL) return;
    for (uint32_t index = 0; index < BLOCKS_CLASS_ROWS; index++) {
        fuzz_whole_classes[index] = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    }
    blocks_require(core_arena_init(&arena, fuzz_whole_arena, sizeof fuzz_whole_arena));
    blocks_require(pageblocks_bind(&fuzz_whole_bound, &fuzz_whole_part, &fuzz_whole_docs, &arena));
}

static fuzz_whole_ctx fuzz_whole_state;

static const pageblocks_asks_ops fuzz_whole_ops = {.now = fuzz_whole_now, .plan = fuzz_whole_plan, .read = fuzz_whole_read};
static const pageblocks_asks_ops fuzz_blocks_ops = {.now = blocks_now, .plan = blocks_plan, .read = blocks_read};

static void fuzz_whole_run(const uint8_t *data, size_t size) {
    fuzz_whole_ctx *ctx = &fuzz_whole_state;
    core_buf_t lines;
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    fuzz_whole_init();
    size_t body_len = size > PAGEBLOCKS_WHOLE_BYTES + 128 ? PAGEBLOCKS_WHOLE_BYTES + 128 : size;
    ctx->body = (core_str_t){.ptr = (const char *)data, .len = body_len};
    ctx->person = (may_person){.person = 7, .flags = MAY_IS_ACTIVE};
    ctx->asking = (may_asking){.person = &ctx->person, .now_s = FUZZ_WHOLE_NOW, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    ctx->rules = (pageblocks_rules){.addresses = fuzz_whole_addr, .address_count = 1, .documents = &fuzz_whole_docs,
                                    .needs = &fuzz_whole_needs, .classes = fuzz_whole_classes, .class_words = fuzz_whole_class_words,
                                    .base_offset_s = 7200};
    pageblocks_ask ask = {.asking = &ctx->asking, .address = core_str_from_cstr("/"), .now_utc = FUZZ_WHOLE_NOW, .wide = 900};
    pageblocks_asks asks = {.context = ctx, .ops = &fuzz_whole_ops, .rules = &ctx->rules};
    memset(fuzz_whole_lines, 0, sizeof fuzz_whole_lines);
    blocks_require(core_buf_init(&lines, fuzz_whole_lines, sizeof fuzz_whole_lines));
    blocks_require(pageblocks_open(&fuzz_whole_look, fuzz_whole_arena, sizeof fuzz_whole_arena));
    blocks_require(pageblocks_begin(&fuzz_whole_look, &ask, &asks));
    for (uint32_t step = 0; turn == PAGEBLOCKS_MORE && step < BLOCKS_STEPS_MAX; step++) turn = pageblocks_step(&fuzz_whole_look, &lines);
    blocks_require(turn == PAGEBLOCKS_DONE);
    fuzz_whole_check_lines();
}

typedef struct fuzz_drawn_tally {
    uint32_t places;
    size_t out_len;
    bool cut;
    bool changed;
    uint8_t reserved[6];
} fuzz_drawn_tally;

static void fuzz_whole_drawn_step_len(fuzz_drawn_tally *tally, size_t add) {
    if (tally->cut || tally->out_len + add > PAGEBLOCKS_WHOLE_BYTES) tally->cut = true;
    else tally->out_len += add;
}

static void fuzz_whole_drawn_miss(fuzz_drawn_tally *tally, const drawnsigns_sign *sign) {
    tally->changed = true;
    if (sign->kind == DRAWNSIGNS_NOT_SHOWN && sign->hidden && sign->first != '\t') return;
    fuzz_whole_drawn_step_len(tally, 1);
}

static bool fuzz_whole_drawn_composed(fuzz_drawn_tally *tally, core_str_t body, const drawnsigns_sign *sign,
                                      const screenframe_letters *letters) {
    char composed[UTF8_MAX_LENGTH];
    core_buf_t scratch;
    core_str_t piece = {.ptr = body.ptr + sign->start, .len = sign->bytes};
    if (sign->hidden || sign->keycap || !core_buf_init(&scratch, composed, sizeof composed)) return false;
    if (!drawnsigns_compose_sign(letters, piece, &scratch)) return false;
    fuzz_whole_drawn_step_len(tally, core_buf_len(&scratch));
    return true;
}

static void fuzz_whole_drawn_step(fuzz_drawn_tally *tally, core_str_t body, const drawnsigns_sign *sign,
                                  const screenframe_letters *letters) {
    if (sign->kind == DRAWNSIGNS_BROWSER && tally->places < 100) {
        if (!tally->cut && tally->out_len + sign->bytes <= PAGEBLOCKS_WHOLE_BYTES) {
            tally->places++;
            tally->out_len += sign->bytes;
        } else {
            tally->cut = true;
        }
        return;
    }
    if (sign->kind == DRAWNSIGNS_FONT) {
        fuzz_whole_drawn_step_len(tally, sign->line_break ? 1 : sign->bytes);
        return;
    }
    if (!fuzz_whole_drawn_composed(tally, body, sign, letters)) fuzz_whole_drawn_miss(tally, sign);
}

static bool fuzz_whole_drawn_expect(core_str_t body, const screenframe_letters *letters, const drawnsigns_bundle *bundle) {
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    fuzz_drawn_tally tally = {0};
    drawnsigns_walk_begin(&walk, body, letters, bundle);
    while (drawnsigns_walk_next(&walk, &sign)) {
        if (!sign.valid) return true;
        fuzz_whole_drawn_step(&tally, body, &sign, letters);
    }
    return tally.changed;
}

static void fuzz_whole_drawn_check_body(core_str_t body, const screenframe_letters *letters, const drawnsigns_bundle *bundle) {
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    uint32_t places = 0;
    fuzz_whole_check_body(body);
    drawnsigns_walk_begin(&walk, body, letters, bundle);
    while (drawnsigns_walk_next(&walk, &sign)) {
        if (sign.kind == DRAWNSIGNS_BROWSER) places++;
    }
    blocks_require(places <= bundle->places);
}

static void fuzz_whole_drawn_check_places(const screenframe_letters *letters, const drawnsigns_bundle *bundle) {
    core_str_t rest = core_str_from_cstr(fuzz_whole_lines);
    core_str_t line = {0};
    core_arena_t arena;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        const json_value_t *root = NULL;
        blocks_require(core_arena_init(&arena, fuzz_whole_parse, sizeof fuzz_whole_parse));
        blocks_require(json_parse(&arena, line, NULL, (json_output_t){&root, NULL}) == JSON_OK);
        const json_value_t *model = json_obj_get(json_obj_get(root, core_str_from_cstr("createSurface")), core_str_from_cstr("dataModel"));
        const json_value_t *rows = json_obj_get(json_obj_get(json_obj_get(model, core_str_from_cstr("b1")), core_str_from_cstr("notes")),
                                                core_str_from_cstr("rows"));
        core_str_t body = {0};
        if (rows != NULL && json_len(rows) > 0 && json_get_str(json_obj_get(json_at(rows, 0), core_str_from_cstr("body")), &body)) {
            fuzz_whole_drawn_check_body(body, letters, bundle);
        }
    }
}

static bool fuzz_whole_drawn_drive(const pageblocks_ask *ask, const pageblocks_asks *asks) {
    core_buf_t lines;
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    bool slot_changed = false;
    memset(fuzz_whole_lines, 0, sizeof fuzz_whole_lines);
    blocks_require(core_buf_init(&lines, fuzz_whole_lines, sizeof fuzz_whole_lines));
    blocks_require(pageblocks_open(&fuzz_whole_look, fuzz_whole_arena, sizeof fuzz_whole_arena));
    blocks_require(pageblocks_begin(&fuzz_whole_look, ask, asks));
    for (uint32_t step = 0; turn == PAGEBLOCKS_MORE && step < BLOCKS_STEPS_MAX; step++) {
        turn = pageblocks_step(&fuzz_whole_look, &lines);
        if (turn == PAGEBLOCKS_MORE) slot_changed = fuzz_whole_look.slots[0].words_changed;
    }
    blocks_require(turn == PAGEBLOCKS_DONE);
    return slot_changed;
}

static screenframe_letters fuzz_whole_letters;
static pageblocks_ask fuzz_whole_ask;
static pageblocks_asks fuzz_whole_asks;

static void fuzz_whole_drawn_run(const uint8_t *data, size_t size) {
    fuzz_whole_ctx *ctx = &fuzz_whole_state;
    const drawnsigns_bundle *bundle = drawnsigns_of(core_str_from_cstr("542d5c7fcc2a"));
    fuzz_whole_init();
    fuzz_whole_letters = screenframe_kit_letters("regular");
    size_t body_len = size > PAGEBLOCKS_WHOLE_BYTES + 128 ? PAGEBLOCKS_WHOLE_BYTES + 128 : size;
    ctx->body = (core_str_t){.ptr = (const char *)data, .len = body_len};
    ctx->person = (may_person){.person = 7, .flags = MAY_IS_ACTIVE};
    ctx->asking = (may_asking){.person = &ctx->person, .now_s = FUZZ_WHOLE_NOW, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    ctx->rules = (pageblocks_rules){.addresses = fuzz_whole_addr, .address_count = 1, .documents = &fuzz_whole_docs,
                                    .needs = &fuzz_whole_needs, .classes = fuzz_whole_classes, .class_words = fuzz_whole_class_words,
                                    .letters = &fuzz_whole_letters, .drawn = bundle, .base_offset_s = 7200};
    fuzz_whole_ask = (pageblocks_ask){.asking = &ctx->asking, .address = core_str_from_cstr("/"), .now_utc = FUZZ_WHOLE_NOW, .wide = 900};
    fuzz_whole_asks = (pageblocks_asks){.context = ctx, .ops = &fuzz_whole_ops, .rules = &ctx->rules};
    bool slot_changed = fuzz_whole_drawn_drive(&fuzz_whole_ask, &fuzz_whole_asks);
    fuzz_whole_drawn_check_places(&fuzz_whole_letters, bundle);
    blocks_require(slot_changed == fuzz_whole_drawn_expect(ctx->body, &fuzz_whole_letters, bundle));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint8_t none[1] = {0};
    blocks_kit *kit = blocks_kit_begin();
    const uint8_t first = size > 0 ? data[0] : 0;
    const uint8_t *rest = size > 1 ? data + 1 : none;
    fuzz_blocks raw = {.data = rest, .size = size > 1 ? size - 1 : 0, .way = first % FUZZ_BLOCKS_WAYS, .whole = kit->asks};
    core_str_t text = {.ptr = (const char *)rest, .len = raw.size};
    if (raw.size > PAGEBLOCKS_ANSWER_BYTES) raw.size = PAGEBLOCKS_ANSWER_BYTES;
    blocks_page(kit, first);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    blocks_kit_give(kit, BLOCKS_READERS);
    kit->arena = FUZZ_BLOCKS_ARENA;
    kit->ask.from = kit->ask.address;
    if (raw.way == FUZZ_HOLDS) kit->ask.holds = text;
    if (raw.way == FUZZ_ADDRESS) kit->ask.from = text;
    kit->asks = (pageblocks_asks){.context = &raw, .ops = &fuzz_blocks_ops, .rules = &kit->rules};
    blocks_require(blocks_kit_run(kit) == PAGEBLOCKS_DONE);
    blocks_require(blocks_kit_sound() && blocks_kit_clean());
    blocks_require(!blocks_kit_says("\"secret\":") && !blocks_kit_says("\"fee\":"));
    if (raw.way != FUZZ_EDITED) blocks_require(!blocks_kit_leaks());
    fuzz_whole_run(rest, raw.size);
    fuzz_whole_drawn_run(rest, raw.size);
    return 0;
}
