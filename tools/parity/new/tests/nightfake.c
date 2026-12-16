#include "tools/parity/new/tests/nightfake.h"

#include <string.h>

#include "lib/rt/rawfile/rawfile.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "tools/parity/new/tests/newkit.h"
#include "tools/parity/new/tests/tillform.h"

enum {
    MONEY = 2,
    EVERY_S = 180,
    BEFORE_S = 2700,
    START_S = 1800,
    RUN_S = 12000,
    PAGE = 100,
    NUMBER_BASE = 20000,
    MILLIS = 1000,
    STORY_BYTES = 256
};

static const char registers[] =
    "ICASH_DOOR_REGISTERS=1\nICASH_BAR_REGISTERS=2,3\n"
    "ICASH_CASH_PAY_TYPES=1\nICASH_CARD_PAY_TYPES=2\nICASH_TIP_ITEMS=TIP\n";

static nightfake_night told;
static uint32_t refused;
static uint16_t order[NIGHTFAKE_RECEIPTS];
static uint16_t stored[NIGHTFAKE_RECEIPTS];
static char story_room[STORY_BYTES];

static void put(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static int64_t time_of(uint32_t index) {
    return told.change_utc - BEFORE_S + (int64_t)index * EVERY_S;
}

static int64_t now_utc(void) {
    return hostsim_wall_ms(&newkit_runner()->sim) / MILLIS;
}

static void sort_by_wall(void) {
    for (uint16_t index = 0; index < NIGHTFAKE_RECEIPTS; index++) {
        uint32_t place = index;
        while (place > 0 && tillform_wall_of(time_of(order[place - 1u])) > tillform_wall_of(time_of(index))) {
            order[place] = order[place - 1u];
            place--;
        }
        order[place] = index;
    }
}

static void put_row(core_buf_t *out, uint32_t index) {
    put(out, "{\"OperationID\":");
    core_buf_put_u64(out, NUMBER_BASE + index);
    put(out, ",\"OperationStatus\":\"NORMAL\",\"OperationType\":\"Sell\",\"OperationCompleteDate\":\"");
    tillform_put_time(out, time_of(index));
    put(out, "\",\"OperationCreateDate\":\"");
    tillform_put_time(out, time_of(index));
    put(out, "\",\"OperationCashRegisterID\":2,\"OperationPayedSum\":\"14.00\"");
}

static bool listed(uint32_t index, int64_t from_wall) {
    return time_of(index) <= now_utc() && tillform_wall_of(time_of(index)) >= from_wall;
}

static void put_page(core_str_t form, core_buf_t *out) {
    char text[TILLFORM_TIME_BYTES + 1];
    int64_t from = tillform_value(form, "OperationCompleteDateFrom", text, sizeof text) ? tillform_wall(text) : 0;
    uint32_t offset = tillform_value(form, "offset", text, sizeof text) ? tillform_number(text) : 0;
    uint32_t seen = 0;
    put(out, "{\"status\":1,\"data\":{\"Data\":[");
    for (uint32_t place = 0; place < NIGHTFAKE_RECEIPTS; place++) {
        if (!listed(order[place], from)) continue;
        if (seen >= offset && seen < offset + PAGE) {
            if (seen > offset) put(out, ",");
            put_row(out, order[place]);
            put(out, "}");
        }
        seen++;
    }
    put(out, "],\"TotalRecords\":");
    core_buf_put_u64(out, seen);
    put(out, "}}");
}

static void put_receipt(core_str_t form, core_buf_t *out) {
    char text[TILLFORM_TIME_BYTES + 1];
    uint32_t number = tillform_value(form, "OperationID", text, sizeof text) ? tillform_number(text) : NUMBER_BASE;
    uint32_t index = number >= NUMBER_BASE && number - NUMBER_BASE < NIGHTFAKE_RECEIPTS ? number - NUMBER_BASE : 0u;
    put(out, "{\"status\":1,\"data\":");
    put_row(out, index);
    put(out, ",\"OperationPosCompleteDate\":\"");
    tillform_put_time(out, time_of(index));
    put(out, "\",\"OperationPayments\":[{\"PaymentPayTypeID\":1,\"PaymentSum\":\"14.00000\"}],"
             "\"OperationSaleItems\":[{\"OperationSaleItemStatus\":\"NORMAL\",\"SaleItemInventoryID\":\"INV-1001\","
             "\"OperationSaleItemPMUQuantity\":\"1.00000\",\"OperationSaleItemPrice\":\"14.00000\"}]}}");
}

static bool asks(const parity_new_asked *asked, const char *operation) {
    return core_str_eq(asked->operation, core_str_from_cstr(operation));
}

static bool silent(void) {
    int64_t since = now_utc() - told.change_utc - told.silent_from_s;
    return since >= 0 && since < told.silent_s;
}

static bool serve(const parity_new_asked *asked, core_buf_t *into) {
    if (silent()) {
        refused++;
        return false;
    }
    if (asks(asked, "login")) put(into, "{\"status\":1,\"data\":{\"session_id\":\"InventedSession06\"}}");
    else if (asks(asked, "operations-list.normal")) put_page(asked->form, into);
    else if (asks(asked, "get-operation")) put_receipt(asked->form, into);
    else put(into, "{\"status\":1,\"data\":{\"TotalRecords\":0,\"Data\":[]}}");
    return true;
}

static bool read_nothing(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    (void)path;
    (void)into;
    return false;
}

static bool is_receipt(const rawfile_record *record) {
    bool event = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
    return event && record->system == MONEY && record->head.kind == MONEY_SALES_RECEIPT_SET && record->payload != NULL;
}

static bool keep(void *context, const rawfile_record *record) {
    money_sales_receipt receipt;
    (void)context;
    if (!is_receipt(record) || record->head.len < sizeof receipt) return true;
    memcpy(&receipt, record->payload, sizeof receipt);
    if (receipt.status != MONEY_RECEIPT_COMPLETE || receipt.receipt < NUMBER_BASE) return true;
    if (receipt.receipt - NUMBER_BASE < NIGHTFAKE_RECEIPTS) stored[receipt.receipt - NUMBER_BASE]++;
    return true;
}

parity_new_rc nightfake_run(const nightfake_night *night) {
    newkit_icash play = {.text = story_room, .venue = registers, .read = read_nothing, .serve = serve};
    core_buf_t text;
    parity_new_rc result;
    told = *night;
    refused = 0;
    memset(stored, 0, sizeof stored);
    sort_by_wall();
    if (!core_buf_init(&text, story_room, sizeof story_room)) return PARITY_NEW_E_ARG;
    put(&text, "case clock-change\nat ");
    core_buf_put_u64(&text, (uint64_t)(told.change_utc - START_S));
    put(&text, "\nticks ");
    core_buf_put_u64(&text, RUN_S);
    put(&text, "\ncall token:caller01 sync.status {}\n");
    if (core_buf_overflow(&text)) return PARITY_NEW_E_ARG;
    result = newkit_play_icash(&play);
    (void)hostsim_records(&newkit_runner()->sim, keep, NULL);
    return result;
}

uint32_t nightfake_refused(void) {
    return refused;
}

static uint32_t count_stored(uint16_t least, uint16_t most) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < NIGHTFAKE_RECEIPTS; index++) count += stored[index] >= least && stored[index] <= most ? 1u : 0u;
    return count;
}

uint32_t nightfake_stored_once(void) {
    return count_stored(1, 1);
}

uint32_t nightfake_stored(void) {
    return count_stored(1, UINT16_MAX);
}

bool nightfake_had_room(void) {
    return core_str_find(core_str_from_cstr(newkit_transcript()), core_str_from_cstr("too large")) == CORE_NPOS;
}
