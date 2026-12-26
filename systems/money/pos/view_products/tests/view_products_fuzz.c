#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"
#include "systems/money/pos/view_products/tests/view_products_data_kit.h"
#include "systems/money/pos/view_products/tests/view_products_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 32, TAIL_CAP = 160, STORED_MAX = 12, PAYLOAD_CAP = 256, BIG_PRODUCTS = 400 };

static const uint16_t fact_kinds[] = {POS_ITEM_SET,        POS_ITEM_NAMED,    POS_ITEM_GONE,       POS_ITEM_DROPPED,
                                      POS_GROUP_SET,       POS_GROUP_DROPPED, POS_CHANGE_SET,      POS_CHANGE_NAMED,
                                      POS_CHANGE_APPLIED,  POS_CHANGE_FAILED, POS_REJECTED,        POS_CATEGORY_SET,
                                      POS_CATEGORY_GONE,   POS_CATEGORY_CHANGE_SET, POS_CATEGORY_APPLIED,
                                      POS_CATEGORY_FAILED, POS_CATEGORY_DROPPED};

static const char *const text_pool[] = {"", "gin", "тоник", "номер 39", "\x01\x7F;", "Gin tonic", "q", "ЛИМОН"};
static const uint32_t key_pool[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 17, 999, 0x80000001u, UINT32_MAX};
static const uint32_t group_pool[] = {0, 5, 7, 9, 12, 15, 77, 99, 0x80000000u, 0x80000001u, 0x80000002u, UINT32_MAX};
static const uint32_t offset_pool[] = {0, 1, 2, 3, 5, 6, 7, 100, 255, 256, 400, 511, 512};

typedef struct fuzz_case {
    pos_answered_products answered;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
    bool agree;
} fuzz_case;

static items_menu small_base;
static items_menu big_base;
static items_menu work;
static vm_model model;
static bool seeded;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t next_random(uint64_t *state) {
    uint64_t mixed = (*state += 0x9E3779B97F4A7C15u);
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    return mixed ^ (mixed >> 31);
}

static uint32_t extreme_id(uint64_t *state) {
    uint64_t choice = next_random(state);
    if (choice % 5u == 0u) return (uint32_t)(choice >> 8);
    return key_pool[(choice >> 3) % (sizeof key_pool / sizeof key_pool[0])];
}

static void put_name(unsigned char *payload, uint32_t offset, uint64_t *state) {
    const char *name = text_pool[next_random(state) % (sizeof text_pool / sizeof text_pool[0])];
    memset(payload + offset, 0, POS_NAME_BYTES);
    memcpy(payload + offset, name, strlen(name));
}

static uint32_t name_offset(uint16_t kind) {
    if (kind == POS_GROUP_SET || kind == POS_ITEM_NAMED || kind == POS_CHANGE_NAMED) return 8;
    return kind == POS_CATEGORY_CHANGE_SET ? 16u : 0u;
}

static void fill_record(uint16_t kind, unsigned char *payload, uint32_t bytes, uint64_t *state) {
    memset(payload, 0, bytes);
    for (uint32_t offset = 0; offset + 4u <= bytes && offset < 32u; offset += 4u) {
        if (next_random(state) % 3u != 0u) memcpy(payload + offset, &(uint32_t){extreme_id(state)}, 4);
    }
    for (uint32_t offset = 0; offset < bytes; offset++) {
        if (next_random(state) % 16u == 0u) payload[offset] = (uint8_t)next_random(state);
    }
    if (name_offset(kind) != 0u && next_random(state) % 2u == 0u) put_name(payload, name_offset(kind), state);
}

static void fold_stored(uint64_t *state) {
    static _Alignas(8) unsigned char payload[PAYLOAD_CAP];
    uint16_t kind = fact_kinds[next_random(state) % (sizeof fact_kinds / sizeof fact_kinds[0])];
    const ev_entry *entry = evcat_entry(&pos_catalog, kind);
    const ev_selector *selector = &items_module.selectors[0];
    ev_head head = {.kind = kind, .seq = 1, .time_us = 1};
    require(entry != NULL && entry->fixed_bytes <= sizeof payload);
    fill_record(kind, payload, entry->fixed_bytes, state);
    if (evcat_layout(entry, payload, entry->fixed_bytes) != EVCAT_VALID) return;
    head.len = entry->fixed_bytes;
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&work, &head, payload);
    }
}

static void seed_small(void) {
    vp_change_spec move = {.change = 3, .rev = 1, .key = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP | POS_FIELD_NAME,
                           .group = POS_GROUP_LOCAL + 1u, .name = "Gin \x01 XL"};
    pos_put_item deleted = vp_put_of(70, 300, VP_SPECIALS);
    deleted.status = POS_STATUS_DELETED;
    require(vp_menu() && vp_local_category(1, 1, "Лятно меню") && vp_add_tonic(0) && vp_held(1, "No \x03 answer") && vp_change(&move));
    require(vp_update(4, 22, POS_FIELD_PRICE, 220) && vp_failed(4, 1, "Item \x02 locked") && vp_retire(5, 40, 1));
    require(vp_put(&deleted, "Old punch") && vp_item(80, -350, VP_SPECIALS, "Summer punch") && vp_pull_complete(75, 1));
    require(vp_item(61, 100, 0, "Loose") && vp_group(77, ""));
    memcpy(&small_base, vp_image(), sizeof small_base);
}

static void seed_big(void) {
    char name[64];
    require(vp_many_products(BIG_PRODUCTS));
    for (uint32_t number = 0; number < POS_CHANGES_CAP; number++) {
        vp_change_spec spec = {.change = number + 1u, .rev = 1, .key = vp_key_of(1000u + number), .kind = POS_CHANGE_UPDATE,
                               .mask = POS_FIELD_NAME | POS_FIELD_PRICE, .price_cents = 700, .name = name};
        memset(name, 0, sizeof name);
        memcpy(name, "Шот с ново много дълго име ", 48);
        name[48] = (char)('0' + number / 100u % 10u);
        name[49] = (char)('0' + number / 10u % 10u);
        name[50] = (char)('0' + number % 10u);
        require(vp_change(&spec));
    }
    memcpy(&big_base, vp_image(), sizeof big_base);
}

static void prepare(const uint8_t *data) {
    uint64_t state = 0;
    uint8_t stored = (uint8_t)(data[15] % (STORED_MAX + 1u));
    if (!seeded) {
        seed_small();
        seed_big();
        seeded = true;
    }
    memcpy(&state, data + 24, sizeof state);
    memcpy(&work, (data[14] & 15u) == 0u ? &big_base : &small_base, sizeof work);
    for (uint8_t record = 0; record < stored; record++) fold_stored(&state);
}

static uint8_t outcome_for(uint16_t tool, uint8_t pick) {
    static const uint8_t writes[] = {POS_OUTCOME_CHANGED, POS_OUTCOME_UNCHANGED, POS_OUTCOME_REFUSED, POS_OUTCOME_DROPPED,
                                     POS_OUTCOME_BAD_ARGUMENTS, POS_OUTCOME_BROKEN};
    if (tool == POS_TOOL_LIST_PRODUCTS || tool == POS_TOOL_GET_PRODUCT_CHANGE) {
        return pick % 4u == 0u ? POS_OUTCOME_BAD_ARGUMENTS : POS_OUTCOME_READ;
    }
    return writes[pick % 6u];
}

static void start_answered(fuzz_case *current, const uint8_t *data) {
    uint16_t tool = data[1] % 12u == 11u ? 159u : (uint16_t)(data[1] % 12u);
    pos_answered_products *answered = &current->answered;
    *answered = vp_answered(tool, data[2] % 8u < 6u ? outcome_for(tool, data[2] / 8u) : (uint8_t)(data[2] % 10u));
    answered->reason = data[3] % 26u;
    answered->key = key_pool[data[4] % (sizeof key_pool / sizeof key_pool[0])];
    answered->other = key_pool[data[5] % (sizeof key_pool / sizeof key_pool[0])];
    answered->group = group_pool[data[6] % (sizeof group_pool / sizeof group_pool[0])];
    answered->tax_group = data[7] % 4u == 0u ? UINT32_MAX : data[7];
    answered->unit = data[8] % 4u == 0u ? UINT32_MAX : data[8];
    answered->offset = offset_pool[data[9] % (sizeof offset_pool / sizeof offset_pool[0])];
    answered->include_retired = (uint8_t)(data[10] % 3u == 0u ? 1u : 0u);
}

static void start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    size_t rest = size - HEADER_BYTES;
    const char *pool = text_pool[data[11] % (sizeof text_pool / sizeof text_pool[0])];
    memset(current, 0, sizeof *current);
    start_answered(current, data);
    current->tail_bytes = (uint32_t)(rest < TAIL_CAP ? rest : TAIL_CAP);
    memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    if ((data[12] & 3u) != 3u) current->tail_bytes = 0;
    if ((data[12] & 3u) == 2u) {
        current->tail_bytes = (uint32_t)strlen(pool);
        memcpy(current->tail, pool, current->tail_bytes);
    }
    current->agree = (data[13] & 7u) != 0u;
    current->answered.text_bytes = current->agree ? (uint16_t)current->tail_bytes : (uint16_t)(data[16] | (data[17] << 8));
    if (current->answered.text_bytes == current->tail_bytes) current->agree = true;
}

static bool text_agrees(const fuzz_case *current, core_str_t shown, bool is_error, bool scratch) {
    vm_input input = {.answered = &current->answered, .tail = current->tail, .tail_bytes = current->tail_bytes, .menu = &work,
                      .scratch = scratch};
    view_products_vm_render(&model, &input);
    if (model.is_error != is_error || model.used != shown.len) return false;
    return model.used == 0u || memcmp(model.text, shown.ptr, model.used) == 0;
}

static void check_direct(const fuzz_case *current, bool with_scratch) {
    core_str_t shown;
    bool is_error = false;
    vp_direct_input input = {.answered = &current->answered, .tail = current->tail, .tail_bytes = current->tail_bytes,
                             .menu = &work, .with_scratch = with_scratch};
    const vp_direct_run *run = vp_direct(&input);
    const ev_entry *entry = evcat_entry(&pos_catalog, POS_CALL_REPLY);
    require(run->reserves == 1u && run->commits == 1u && run->reserved_kind == POS_CALL_REPLY);
    require(entry != NULL && evcat_layout(entry, run->bytes, run->reserved_bytes) == EVCAT_VALID);
    require(vp_direct_text(run, &shown, &is_error));
    require(text_agrees(current, shown, is_error, with_scratch));
}

static bool view_products_fuzz_unique_pos_ids(const items_menu *menu) {
    for (uint32_t first = 0; first < POS_ITEMS_CAP; first++) {
        uint32_t pos_id = menu->items[first].pos_id;
        if (menu->items[first].key == 0u || pos_id == 0u) continue;
        for (uint32_t second = first + 1u; second < POS_ITEMS_CAP; second++) {
            if (menu->items[second].key != 0u && menu->items[second].pos_id == pos_id) return false;
        }
    }
    return true;
}

static bool view_products_fuzz_unique_change_ids(const items_menu *menu) {
    static uint32_t ids[POS_CHANGES_CAP];
    size_t count = items_changes(menu, ids, POS_CHANGES_CAP);
    items_change_info first_info;
    items_change_info second_info;
    for (size_t first = 0; first < count; first++) {
        if (!items_change_get(menu, ids[first], &first_info)) continue;
        for (size_t second = first + 1u; second < count; second++) {
            if (!items_change_get(menu, ids[second], &second_info)) continue;
            if (first_info.pos_id == 0u && second_info.pos_id == 0u && first_info.key == second_info.key) return false;
            if (first_info.pos_id != 0u && first_info.pos_id == second_info.pos_id) return false;
        }
    }
    return true;
}

static void view_products_fuzz_check_open_table(const vp_direct_run *run, const rows_table *table, bool unique_ids) {
    call_reply fixed = {0};
    rows_data data;
    rows_place found = {0};
    if (unique_ids) {
        view_products_kit_bytes raw = {.payload = run->bytes, .bytes = run->reserved_bytes};
        require(view_products_kit_open_payload(&raw, table, &data, &fixed));
        require(view_products_kit_row_count(&data) <= ROWS_PAGE_ROWS);
        return;
    }
    require(run->reserved_bytes >= CALL_REPLY_BYTES);
    memcpy(&fixed, run->bytes, sizeof fixed);
    require(fixed.conn == view_products_kit_page_conn && fixed.overflow == 0u && fixed.is_error == 0u);
    require(fixed.bytes == run->reserved_bytes - CALL_REPLY_BYTES);
    require(rows_data_open(&data, run->bytes + CALL_REPLY_BYTES, fixed.bytes, table));
    require(!rows_data_unnamed(&data, &found));
    require(view_products_kit_row_count(&data) <= ROWS_PAGE_ROWS);
}

static void view_products_fuzz_check_page_error(const vp_direct_run *run) {
    call_reply fixed = {0};
    require(run->reserved_bytes == CALL_REPLY_BYTES);
    memcpy(&fixed, run->bytes, sizeof fixed);
    require(fixed.conn == view_products_kit_page_conn && fixed.overflow == 0u && fixed.is_error == 1u);
    require(fixed.bytes == 0u);
}

static void view_products_fuzz_check_change(const fuzz_case *current, const vp_direct_run *run) {
    items_view shown;
    if (current->answered.key == 0u) {
        view_products_fuzz_check_open_table(run, &view_products_changes_table, view_products_fuzz_unique_change_ids(&work));
        return;
    }
    if (!items_item_view(&work, current->answered.key, &shown)) {
        view_products_fuzz_check_page_error(run);
        return;
    }
    view_products_fuzz_check_open_table(run, &view_products_one_table, true);
}

static void view_products_fuzz_check_page(const fuzz_case *current, bool with_scratch) {
    pos_answered_products page_answered = current->answered;
    vp_direct_input input = {.answered = &page_answered, .tail = current->tail, .tail_bytes = current->tail_bytes,
                             .menu = &work, .with_scratch = with_scratch};
    const vp_direct_run *run;
    const ev_entry *entry = evcat_entry(&pos_catalog, POS_CALL_REPLY);
    bool readable = current->agree && with_scratch && current->answered.outcome == POS_OUTCOME_READ;
    page_answered.call.ticket.conn = view_products_kit_page_conn;
    run = vp_direct(&input);
    require(run->reserves == 1u && run->commits == 1u && run->reserved_kind == POS_CALL_REPLY);
    require(entry != NULL && evcat_layout(entry, run->bytes, run->reserved_bytes) == EVCAT_VALID);
    if (!readable) return;
    if (current->answered.call.ticket.tool == POS_TOOL_LIST_PRODUCTS) {
        view_products_fuzz_check_open_table(run, &view_products_list_table, view_products_fuzz_unique_pos_ids(&work));
    } else if (current->answered.call.ticket.tool == POS_TOOL_GET_PRODUCT_CHANGE && current->tail_bytes == 0u) {
        view_products_fuzz_check_change(current, run);
    }
}

static void check_kit(const fuzz_case *current) {
    core_str_t shown;
    bool is_error = false;
    require(vp_reset());
    require(evtest_kit_preset(vp_kit(), "pos.menu", &work, sizeof work) == EVTEST_OK);
    require(vp_deliver(&current->answered, current->tail, current->tail_bytes) == EVTEST_OK);
    require(vp_rendered(&shown, &is_error));
    require(text_agrees(current, shown, is_error, true));
}

static void view_products_fuzz_open_direct(const unsigned char *place, uint32_t bytes, uint32_t capacity,
                                           const rows_table *table) {
    rows_data data;
    rows_place found = {0};
    require(bytes <= capacity);
    require(rows_data_open(&data, place, bytes, table));
    require(!rows_data_unnamed(&data, &found));
}

static void view_products_fuzz_check_reads(const fuzz_case *current) {
    static view_products_scratch scratch;
    static unsigned char place[ROWS_TAIL_MAX];
    uint32_t capacity = (current->answered.tax_group % (ROWS_TAIL_MAX + 1u));
    uint32_t bytes = 0;
    uint32_t before = 0;
    uint32_t parsed = 0;
    uint8_t rows = (uint8_t)(current->answered.unit % 42u);
    view_products_read read = {.menu = &work, .scratch = &scratch, .group = current->answered.group,
                               .product = current->answered.key, .before = current->answered.offset, .rows = rows,
                               .owner = (current->answered.unit & 64u) != 0u};
    core_str_t text = {.ptr = (const char *)current->tail, .len = current->tail_bytes};
    if (view_products_list_collect(&read, place, capacity, &bytes)) {
        view_products_fuzz_open_direct(place, bytes, capacity, &view_products_page_table);
    }
    if (view_products_changes_collect(&read, place, capacity, &bytes)) {
        view_products_fuzz_open_direct(place, bytes, capacity, &view_products_waiting_table);
    }
    if (view_products_one_collect(&read, place, capacity, &bytes)) {
        view_products_fuzz_open_direct(place, bytes, capacity, &view_products_page_table);
    }
    (void)view_products_list_before(&read, text, &before);
    (void)view_products_changes_before(&read, text, &before);
    (void)view_products_group_from_text(text, &parsed);
    (void)view_products_product_from_text(&work, text, &parsed);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    bool with_scratch;
    if (size < HEADER_BYTES) return 0;
    prepare(data);
    start_case(&current, data, size);
    with_scratch = (data[14] & 0xC0u) != 0xC0u;
    check_direct(&current, with_scratch);
    view_products_fuzz_check_page(&current, with_scratch);
    view_products_fuzz_check_reads(&current);
    if (current.agree && (data[14] & 0x70u) == 0x70u) check_kit(&current);
    return 0;
}
