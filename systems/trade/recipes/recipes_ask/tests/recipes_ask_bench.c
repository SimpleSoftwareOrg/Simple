#include "systems/trade/recipes/recipes_ask/tests/recipes_ask_bench.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/view/rows/rows.h"

enum { PART_BYTES = sizeof(recipes_part), HEAD_BYTES = sizeof(recipes_recipe_set) };

enum { RECORD_BYTES = sizeof(mix_sold_product), NIGHT_HEAD_BYTES = sizeof(mix_night_sold) };

enum { AREA_BYTES = 1048576, JOURNAL_BYTES = 8388608, SENT_BYTES = CALL_REQUEST_BYTES + BENCH_TAIL_MAX + 16 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(recipes_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static recipes_keep_state keep_state;
static recipes_keep_state staged;
static recipes_sold_state sold_state;
static recipes_sold_state staged_sold;
static unsigned char night_payload[sizeof(mix_night_sold) + MIX_SOLD_MAX * sizeof(mix_sold_product)];
static evtest_kit kit;

static const ev_selector sold_selectors[] = {{.name = "recipes.sold", .bytes = sizeof(recipes_sold_book)}};

static const ev_module sold_standin = {.name = "recipes.sold", .selectors = sold_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(recipes_sold_state)};

static ev_selector keep_selector;
static ev_module keep_standin;

static const ev_instance instances[] = {
    {.module = &keep_standin, .state = &keep_state, .state_bytes = sizeof keep_state},
    {.module = &recipes_ask_module},
    {.module = &sold_standin, .state = &sold_state, .state_bytes = sizeof sold_state},
};

static const ev_subsystem subsystem = {.name = "recipes", .catalog = &recipes_catalog, .instances = instances, .instance_count = 3};

static const ev_kind_ref inputs[] = {
    {RECIPES_CALL_ASKED, &call_asked_entry},
};

static void stand_in_for_keep(void) {
    keep_selector = recipes_keep_module.selectors[0];
    keep_selector.fold_count = keep_selector.fold_count - 1u;
    keep_standin = recipes_keep_module;
    keep_standin.selectors = &keep_selector;
    keep_standin.slots = NULL;
    keep_standin.slot_count = 0;
}

static bool bench_open(void) {
    evtest_config config = {.system_name = "trade", .subsystem = &subsystem, .foreign = &trade_foreign, .module = "recipes.ask",
                            .area = area, .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    stand_in_for_keep();
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool recipes_ask_bench_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) opened = bench_open();
    if (!opened) return false;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    memset(&staged, 0, sizeof staged);
    memset(&staged_sold, 0, sizeof staged_sold);
    return recipes_ask_bench_preset();
}

bool recipes_ask_bench_preset(void) {
    if (evtest_kit_preset(&kit, "recipes.book", &staged.book, sizeof staged.book) != EVTEST_OK) return false;
    return evtest_kit_preset(&kit, "recipes.sold", &staged_sold.book, sizeof staged_sold.book) == EVTEST_OK;
}

recipes_sold_book *bench_sold(void) {
    return &staged_sold.book;
}

void bench_night(int32_t night, uint16_t count, const mix_sold_product *lines) {
    const ev_fold *fold = &recipes_sold_module.selectors[0].folds[0];
    mix_night_sold event = {.night = night, .count = count, .final = 1};
    uint32_t tail_bytes = count;
    ev_head head;
    tail_bytes *= RECORD_BYTES;
    head = (ev_head){.len = NIGHT_HEAD_BYTES + tail_bytes, .kind = fold->kind, .seq = 1};
    memcpy(night_payload, &event, sizeof event);
    if (tail_bytes > 0u) memcpy(night_payload + sizeof event, lines, tail_bytes);
    fold->fold(&staged_sold, &head, night_payload);
}

recipes_book *recipes_ask_bench_book(void) {
    return &staged.book;
}

const recipes_book *bench_kept(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "recipes.book", &bytes);
}

void recipes_ask_bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    const ev_selector *selector = &recipes_keep_module.selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind == kind) fold->fold(&staged, &head, payload);
    }
}

void bench_item(uint32_t pos_id, uint32_t group, const char *name) {
    pos_put_item item = {.pos_id = pos_id, .price_cents = 650, .groups = {group}, .n_groups = group != 0u ? 1 : 0};
    pos_put_name named = {.pos_id = pos_id};
    memcpy(named.name, name, strlen(name) < sizeof named.name ? strlen(name) : sizeof named.name);
    recipes_ask_bench_fold(TRADE_FOREIGN_POS_PUT_ITEM, &item, sizeof item);
    recipes_ask_bench_fold(TRADE_FOREIGN_POS_PUT_ITEM_NAME, &named, sizeof named);
}

void bench_category(uint32_t group, const char *name) {
    pos_group event = {.group = group};
    strncpy(event.name, name, sizeof event.name - 1u);
    recipes_ask_bench_fold(TRADE_FOREIGN_POS_PUT_CATEGORY_NAME, &event, sizeof event);
}

void bench_size(uint32_t stock, uint8_t unit, int32_t size_milli) {
    recipes_size_set event = {.stock = stock, .unit = unit, .size_milli = size_milli};
    recipes_ask_bench_fold(RECIPES_SIZE_SET, &event, sizeof event);
}

void bench_article(uint32_t product, int32_t pack_milli) {
    uint8_t unit = product >= RECIPES_KEEP_OWN_STOCK_MIN ? RECIPES_UNIT_ML : RECIPES_UNIT_PIECE;
    staged.book.links[staged.book.link_count] = (recipes_link){.stock = product, .pack_milli = pack_milli, .code = "W-75", .unit = unit};
    staged.book.link_count++;
}

void bench_recipe(uint32_t product, uint8_t count, const recipes_part *parts) {
    static unsigned char payload[sizeof(recipes_recipe_set) + RECIPES_PARTS_MAX * sizeof(recipes_part)];
    recipes_recipe_set head = {.product = product, .count = count};
    uint32_t bytes = count;
    bytes *= PART_BYTES;
    memcpy(payload, &head, sizeof head);
    if (bytes > 0u) memcpy(payload + sizeof head, parts, bytes);
    recipes_ask_bench_fold(RECIPES_RECIPE_SET, payload, HEAD_BYTES + bytes);
}

bool bench_menu(void) {
    bench_category(BENCH_GROUP_GIN, "Stock: Gin");
    bench_category(BENCH_GROUP_MIXERS, "Stock: Syrups & Mixers");
    bench_category(BENCH_GROUP_DRINKS, "Long drinks");
    bench_category(BENCH_GROUP_DOOR, "Door");
    bench_item(BENCH_GIN, BENCH_GROUP_GIN, "House gin");
    bench_item(BENCH_TONIC, BENCH_GROUP_MIXERS, "Tonic water");
    bench_item(BENCH_LEMON, BENCH_GROUP_MIXERS, "Lemon");
    bench_item(BENCH_GIN_TONIC, BENCH_GROUP_DRINKS, "Gin tonic");
    bench_item(BENCH_LEMONADE, BENCH_GROUP_DRINKS, "Lemonade");
    bench_item(BENCH_ENTRY, BENCH_GROUP_DOOR, "Entry 10");
    bench_size(BENCH_GIN, RECIPES_UNIT_ML, 700000);
    bench_size(BENCH_TONIC, RECIPES_UNIT_ML, 1000000);
    bench_size(BENCH_LEMON, RECIPES_UNIT_PIECE, 24000);
    return recipes_ask_bench_preset();
}

uint32_t recipes_ask_bench_length(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) length++;
    return length;
}

call_request bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = BENCH_CONN, .person = BENCH_PERSON, .tool = tool, .caller = CALL_CALLER_PERSON},
                         .starts = 3, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}, .args_bytes = args_bytes};
    return call;
}

evtest_rc recipes_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes) {
    evtest_event event = {.kind = RECIPES_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent, .time_us = 1000,
                          .stored = true};
    if (tail_bytes > BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0u) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc recipes_ask_bench_ask_as(uint16_t tool, uint32_t person, const char *arguments) {
    uint32_t length = recipes_ask_bench_length(arguments);
    call_request call = bench_call(tool, length);
    call.ticket.person = person;
    return recipes_ask_bench_send(&call, arguments, length);
}

evtest_rc recipes_ask_bench_ask(uint16_t tool, const char *arguments) {
    return recipes_ask_bench_ask_as(tool, BENCH_PERSON, arguments);
}

uint32_t recipes_ask_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t recipes_ask_bench_output_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

bool recipes_ask_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *bytes = head.len;
    return true;
}

const char *recipes_ask_bench_reply(bool *is_error) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    call_reply fixed;
    core_buf_t buffer;
    uint32_t last = recipes_ask_bench_outputs();
    if (last == 0u || recipes_ask_bench_output_kind(last - 1u) != RECIPES_CALL_REPLY) return NULL;
    if (!recipes_ask_bench_output_payload(last - 1u, &payload, &bytes) || bytes < CALL_REPLY_BYTES) return NULL;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != BENCH_CONN || !core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return NULL;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return NULL;
    rendered[core_buf_str(&buffer).len] = 0;
    *is_error = fixed.is_error != 0u;
    return rendered;
}

static bool answer_with(uint16_t tool, const char *arguments, const char *text, bool error) {
    bool is_error = !error;
    const char *reply = NULL;
    if (recipes_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    reply = recipes_ask_bench_reply(&is_error);
    return reply != NULL && is_error == error && strcmp(reply, text) == 0;
}

bool recipes_ask_bench_answer_is(uint16_t tool, const char *arguments, const char *text) {
    return answer_with(tool, arguments, text, false);
}

bool recipes_ask_bench_refused_is(uint16_t tool, const char *arguments, const char *text) {
    return answer_with(tool, arguments, text, true) && recipes_ask_bench_outputs() == 1u;
}

evtest_rc recipes_ask_bench_fold_outputs(void) {
    return evtest_kit_fold_outputs(&kit);
}
