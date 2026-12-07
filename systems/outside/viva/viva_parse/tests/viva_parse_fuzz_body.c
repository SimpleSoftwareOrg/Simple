#include <string.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz_call.h"

enum { SMALL_SIZES = 13, BIG_SIZES = 16, PAYEE_SIZES = 12, DETAILED = 24, SLOTS_MAX = 8, DEEP = 15, COPY_MOST = 1024 };

enum { SLOT_SUCCESS, SLOT_ERROR, SLOT_LIST, SLOT_TOKEN, SLOT_EXPIRES, SLOT_TEXT, SLOT_DEEP };

typedef struct body_slots {
    uint8_t slots[SLOTS_MAX];
    uint32_t count;
} body_slots;

static const uint32_t big_sizes[BIG_SIZES] = {63, 64, 65, 127, 128, 129, 499, 500, 501, 767, 768, 769, 831, 832, 833, 900};
static const uint32_t payee_sizes[PAYEE_SIZES] = {31, 32, 33, 34, 64, 65, 96, 97, 127, 128, 129, 150};
static uint32_t ends[VIVA_FUZZ_ROWS_MAX];

static uint32_t list_size(viva_fuzz_bytes *bytes, uint16_t operation) {
    uint8_t pick = viva_fuzz_byte(bytes);
    if ((pick & 0x1Fu) != 0x1Fu) return pick % SMALL_SIZES;
    pick = viva_fuzz_byte(bytes);
    if (operation == VIVA_OP_BENEFICIARIES) return payee_sizes[pick % PAYEE_SIZES];
    return big_sizes[pick % BIG_SIZES];
}

static void detailed(viva_fuzz_bytes *bytes, viva_fuzz_call *call, uint32_t index) {
    if (call->operation == VIVA_OP_SALES) viva_fuzz_sale_element(bytes, call, index);
    else if (call->operation == VIVA_OP_WALLETS) viva_fuzz_balance_element(bytes, call, index);
    else if (call->operation == VIVA_OP_ACCOUNT_TXNS) viva_fuzz_txn_element(bytes, call, index);
    else viva_fuzz_payee_element(bytes, call, index);
}

static void filler(viva_fuzz_call *call, uint32_t index, uint8_t pick) {
    viva_fuzz_value value = {.len = 0, .overlong = false};
    viva_fuzz_value_filler(&value, pick);
    viva_fuzz_doc_value(&value);
    call->puts[index] = false;
    if (index < VIVA_FUZZ_PAYEE_ROWS) call->payees[index].ok = false;
}

static void deep(viva_fuzz_call *call, uint32_t index) {
    for (uint32_t level = 0; level < DEEP; level++) viva_fuzz_doc_put("[");
    for (uint32_t level = 0; level < DEEP; level++) viva_fuzz_doc_put("]");
    call->puts[index] = false;
    if (index < VIVA_FUZZ_PAYEE_ROWS) call->payees[index].ok = false;
    if (call->envelope.root == VIVA_FUZZ_ROOT_OBJECT) call->envelope.broken = true;
}

static void copy(viva_fuzz_call *call, uint32_t index, uint32_t from) {
    viva_fuzz_doc_copy(call->starts[from], ends[from] - call->starts[from]);
    call->puts[index] = call->puts[from];
    call->records[index] = call->records[from];
    if (index < VIVA_FUZZ_PAYEE_ROWS) call->payees[index] = call->payees[from];
}

static void element(viva_fuzz_bytes *bytes, viva_fuzz_call *call, uint32_t index, uint8_t pattern) {
    uint8_t pick = index < DETAILED || (pattern & 1u) != 0 ? viva_fuzz_byte(bytes) : 0u;
    bool payees = call->operation == VIVA_OP_BENEFICIARIES;
    if ((pick & 0xF0u) == 0xF0u) {
        if (pick == 0xFFu) deep(call, index);
        else filler(call, index, pick);
    } else if (index < DETAILED || (payees && index < VIVA_FUZZ_PAYEE_ROWS && (pattern & 2u) != 0)) {
        detailed(bytes, call, index);
    } else if ((pattern & 4u) != 0 && index % 4u == 0 && ends[(index / 4u + pick) % DETAILED] -
                                                         call->starts[(index / 4u + pick) % DETAILED] <= COPY_MOST) {
        copy(call, index, (index / 4u + pick) % DETAILED);
    } else {
        filler(call, index, (uint8_t)(pattern >> 4));
    }
}

void viva_fuzz_list(viva_fuzz_bytes *bytes, viva_fuzz_call *call) {
    uint32_t count = list_size(bytes, call->operation);
    uint8_t pattern = viva_fuzz_byte(bytes);
    if (call->operation == VIVA_OP_BENEFICIARIES && count > VIVA_FUZZ_PAYEE_ROWS) count = VIVA_FUZZ_PAYEE_ROWS;
    call->elements = count;
    viva_fuzz_doc_put("[");
    for (uint32_t index = 0; index < count; index++) {
        viva_fuzz_doc_blank(bytes);
        if (index > 0) viva_fuzz_doc_put(",");
        viva_fuzz_doc_blank(bytes);
        call->starts[index] = viva_fuzz_doc_used();
        element(bytes, call, index, pattern);
        ends[index] = viva_fuzz_doc_used();
    }
    viva_fuzz_doc_blank(bytes);
    call->starts[count] = viva_fuzz_doc_used();
    call->first_offset = call->starts[0];
    viva_fuzz_doc_put("]");
}

static void take_success(viva_fuzz_bytes *bytes, viva_fuzz_call *call) {
    static const char *const texts[6] = {"true", "false", "\"true\"", "null", "1", "{\"Success\":true}"};
    static const uint8_t flags[6] = {VIVA_FUZZ_FLAG_TRUE, VIVA_FUZZ_FLAG_FALSE, VIVA_FUZZ_FLAG_BAD,
                                     VIVA_FUZZ_FLAG_BAD,  VIVA_FUZZ_FLAG_BAD,   VIVA_FUZZ_FLAG_BAD};
    uint8_t pick = viva_fuzz_mode(bytes);
    uint32_t choice = pick < VIVA_FUZZ_WILD ? 0u : pick % 6u;
    viva_fuzz_doc_put(texts[choice]);
    call->envelope.success = flags[choice];
}

static void take_error(viva_fuzz_bytes *bytes, viva_fuzz_call *call) {
    viva_fuzz_value value = {.len = 0, .overlong = false};
    viva_fuzz_number parsed;
    uint8_t pick = viva_fuzz_mode(bytes);
    if (pick < VIVA_FUZZ_WILD) {
        viva_fuzz_doc_put((pick & 1u) != 0 ? "0" : "null");
        return;
    }
    viva_fuzz_number_value(bytes, &value, &parsed);
    viva_fuzz_doc_value(&value);
    call->envelope.error_bad = !parsed.null && (!parsed.ok || parsed.value > UINT32_MAX);
    call->envelope.error_code = parsed.ok && parsed.value <= UINT32_MAX ? (uint32_t)parsed.value : 0u;
}

static void take_list(viva_fuzz_bytes *bytes, viva_fuzz_call *call) {
    static const char *const others[3] = {"{}", "null", "\"[]\""};
    static const uint8_t lists[3] = {VIVA_FUZZ_LIST_OBJECT, VIVA_FUZZ_LIST_OTHER, VIVA_FUZZ_LIST_OTHER};
    uint8_t pick = viva_fuzz_mode(bytes);
    if (pick < VIVA_FUZZ_WILD || (pick & 3u) == 3u) {
        call->envelope.list = VIVA_FUZZ_LIST_ARRAY;
        viva_fuzz_list(bytes, call);
        return;
    }
    viva_fuzz_doc_put(others[pick & 3u]);
    call->envelope.list = lists[pick & 3u];
}

static void slot_value(viva_fuzz_bytes *bytes, viva_fuzz_call *call, uint8_t slot) {
    static const char *const names[] = {"Success", "ErrorCode", "Transactions", "access_token", "expires_in",
                                        "ErrorText", "Deep"};
    viva_fuzz_doc_key(bytes, names[slot]);
    if (slot == SLOT_SUCCESS) take_success(bytes, call);
    if (slot == SLOT_ERROR) take_error(bytes, call);
    if (slot == SLOT_LIST) take_list(bytes, call);
    if (slot == SLOT_TOKEN) viva_fuzz_doc_put("\"x\"");
    if (slot == SLOT_EXPIRES) viva_fuzz_doc_put("300");
    if (slot == SLOT_TEXT) viva_fuzz_doc_put("\"Transactions\"");
    if (slot != SLOT_DEEP) return;
    for (uint32_t level = 0; level <= DEEP; level++) viva_fuzz_doc_put("[");
    for (uint32_t level = 0; level <= DEEP; level++) viva_fuzz_doc_put("]");
}

static void choose_slots(viva_fuzz_bytes *bytes, body_slots *slots) {
    uint8_t present = viva_fuzz_mode(bytes);
    uint8_t repeat = viva_fuzz_byte(bytes);
    slots->count = 0;
    for (uint8_t slot = SLOT_SUCCESS; slot <= SLOT_DEEP; slot++) {
        bool wanted = slot <= SLOT_LIST ? (present >> slot & 1u) == 0 || present < VIVA_FUZZ_WILD : (repeat >> slot & 1u) != 0;
        if (wanted) slots->slots[slots->count++] = slot;
    }
    if (present >= VIVA_FUZZ_WILD && (repeat & 3u) == 3u && slots->count > 0) {
        slots->slots[slots->count] = slots->slots[(repeat >> 2) % slots->count];
        slots->count++;
    }
    for (uint32_t place = slots->count; place > 1u; place--) {
        uint32_t other = viva_fuzz_byte(bytes) % place;
        uint8_t held = slots->slots[place - 1u];
        slots->slots[place - 1u] = slots->slots[other];
        slots->slots[other] = held;
    }
}

static void object_root(viva_fuzz_bytes *bytes, viva_fuzz_call *call) {
    static body_slots slots;
    uint32_t seen = 0;
    choose_slots(bytes, &slots);
    call->envelope.root = VIVA_FUZZ_ROOT_OBJECT;
    viva_fuzz_doc_put("{");
    for (uint32_t place = 0; place < slots.count; place++) {
        uint8_t slot = slots.slots[place];
        viva_fuzz_doc_blank(bytes);
        if (place > 0) viva_fuzz_doc_put(",");
        viva_fuzz_doc_blank(bytes);
        if (slot <= SLOT_EXPIRES && (seen >> slot & 1u) != 0) call->envelope.broken = true;
        seen |= 1u << slot;
        slot_value(bytes, call, slot);
        if (slot == SLOT_DEEP) call->envelope.broken = true;
    }
    viva_fuzz_doc_blank(bytes);
    viva_fuzz_doc_put("}");
}

static void cut_last(viva_fuzz_call *call) {
    core_str_t body = viva_fuzz_doc_body();
    char last;
    if (body.len == 0) return;
    last = body.ptr[body.len - 1u];
    viva_fuzz_doc_cut(viva_fuzz_doc_used() - 1u);
    if (last != ' ' && last != '\n' && last != '\t' && last != '\r') call->envelope.broken = true;
}

static void spoil(viva_fuzz_bytes *bytes, viva_fuzz_call *call) {
    uint8_t pick = viva_fuzz_byte(bytes);
    if ((pick & 0xF0u) != 0xF0u) return;
    if ((pick & 3u) == 1u) {
        cut_last(call);
        return;
    }
    if ((pick & 3u) == 0) viva_fuzz_doc_put(" x");
    if ((pick & 3u) == 2u) viva_fuzz_doc_put(" {}");
    if ((pick & 3u) == 3u) viva_fuzz_doc_put("\r\n\t ");
    if ((pick & 3u) != 3u) call->envelope.broken = true;
}

void viva_fuzz_body(viva_fuzz_bytes *bytes, viva_fuzz_call *call) {
    static const char *const scalars[4] = {"5", "null", "\"x\"", ""};
    uint8_t pick = viva_fuzz_byte(bytes);
    bool object = call->operation == VIVA_OP_SALES ? pick < 0xF0u : (pick & 0xF8u) == 0xE0u;
    viva_fuzz_doc_reset();
    viva_fuzz_doc_blank(bytes);
    if (object) {
        object_root(bytes, call);
    } else if (pick < 0xF8u) {
        call->envelope.root = VIVA_FUZZ_ROOT_ARRAY;
        viva_fuzz_list(bytes, call);
    } else {
        call->envelope.root = VIVA_FUZZ_ROOT_OTHER;
        viva_fuzz_doc_put(scalars[pick & 3u]);
        if ((pick & 3u) == 3u) call->envelope.broken = true;
    }
    viva_fuzz_doc_blank(bytes);
    spoil(bytes, call);
}
