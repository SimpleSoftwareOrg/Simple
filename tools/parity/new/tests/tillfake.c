#include "tools/parity/new/tests/tillfake.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "tools/parity/new/tests/newkit.h"

enum {
    MONEY = 2,
    START = 1796119200,
    FIRST = START - 60000,
    EVERY_S = 20,
    BLOCK_FROM = 500,
    BLOCK_END = 650,
    CUT_FROM = 1880,
    CUT_END = 1896,
    PAGE = 100,
    NUMBERS = 2311,
    NUMBER_STEP = 7,
    NUMBER_BASE = 10000,
    UTC_OFFSET = 7200,
    DAY_S = 86400,
    HOUR_S = 3600,
    MINUTE_S = 60,
    TEN = 10,
    DATE_BYTES = 10,
    TIME_BYTES = 19
};

typedef struct page_asked {
    int64_t from;
    uint32_t offset;
} page_asked;

static const char story[] =
    "case many-receipts\n"
    "at 1796119200\n"
    "ticks 1900\ncall token:caller01 sync.status {}\n"
    "ticks 9600\ncall token:caller01 sync.status {}\n";

static const char registers[] =
    "ICASH_DOOR_REGISTERS=1\nICASH_BAR_REGISTERS=2,3\n"
    "ICASH_CASH_PAY_TYPES=1\nICASH_CARD_PAY_TYPES=2\nICASH_TIP_ITEMS=TIP\n";

static tillfake_crash crash_when;
static uint32_t crash_steps;
static uint32_t pages_now;
static bool cut_seen;
static bool cut_equal;
static page_asked last_page;
static uint32_t repeats_now;
static uint32_t repeats_most;
static uint16_t stored[TILLFAKE_RECEIPTS];

static void put(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static int64_t time_of(uint32_t index) {
    if (index >= BLOCK_FROM && index < BLOCK_END) index = BLOCK_FROM;
    if (index >= CUT_FROM && index < CUT_END) index = CUT_FROM;
    return (int64_t)FIRST + (int64_t)index * EVERY_S;
}

static uint32_t number_of(uint32_t index) {
    return NUMBER_BASE + index * NUMBER_STEP % NUMBERS;
}

static uint32_t index_of(uint32_t number) {
    for (uint32_t index = 0; index < TILLFAKE_RECEIPTS; index++) {
        if (number_of(index) == number) return index;
    }
    return TILLFAKE_RECEIPTS;
}

static void put_two(core_buf_t *out, int64_t value) {
    core_buf_put_u64(out, (uint64_t)(value / TEN));
    core_buf_put_u64(out, (uint64_t)(value % TEN));
}

static void put_time(core_buf_t *out, int64_t utc) {
    char day_text[DATE_BYTES + 1] = {0};
    int32_t day = eutime_local_day(utc, UTC_OFFSET);
    int64_t second = utc + eutime_offset_s(utc, UTC_OFFSET) - (int64_t)day * DAY_S;
    (void)eutime_day_to_text(day, day_text, sizeof day_text);
    put(out, day_text);
    put(out, " ");
    put_two(out, second / HOUR_S);
    put(out, ":");
    put_two(out, second % HOUR_S / MINUTE_S);
    put(out, ":");
    put_two(out, second % MINUTE_S);
}

static bool value_of(core_str_t form, const char *name, char *out, size_t room) {
    core_str_t pair;
    core_str_t key;
    core_str_t value;
    size_t length = 0;
    memset(out, 0, room);
    while (form.len > 0) {
        (void)core_str_split_once(form, core_str_from_cstr("&"), &pair, &form);
        if (!core_str_split_once(pair, core_str_from_cstr("="), &key, &value) || !core_str_eq(key, core_str_from_cstr(name))) continue;
        for (size_t index = 0; index < value.len && length + 1u < room; index++) {
            if (value.ptr[index] != '%' || index + 2u >= value.len) {
                out[length++] = value.ptr[index];
                continue;
            }
            out[length++] = value.ptr[index + 1u] == '2' ? ' ' : ':';
            index += 2u;
        }
        return true;
    }
    return false;
}

static uint32_t number_in(const char *text) {
    uint32_t value = 0;
    while (*text >= '0' && *text <= '9') value = value * TEN + (uint32_t)(*text++ - '0');
    return value;
}

static int64_t utc_in(const char *text) {
    int32_t day = 0;
    uint32_t hour = number_in(text + 11);
    uint32_t minute = number_in(text + 14);
    uint32_t second = number_in(text + 17);
    if (!eutime_day_from_text((core_str_t){text, DATE_BYTES}, &day)) return 0;
    return eutime_local_to_utc(day, (int32_t)(hour * HOUR_S + minute * MINUTE_S + second), UTC_OFFSET);
}

static uint32_t first_from(int64_t from) {
    uint32_t index = 0;
    while (index < TILLFAKE_RECEIPTS && time_of(index) < from) index++;
    return index;
}

static uint32_t shown_at(const page_asked *page, uint32_t place) {
    uint32_t low = place;
    uint32_t high = place;
    if (page->from % 2 == 0) return place;
    while (low > 0 && time_of(low - 1u) == time_of(place)) low--;
    while (high + 1u < TILLFAKE_RECEIPTS && time_of(high + 1u) == time_of(place)) high++;
    return low + high - place;
}

static void crash_soon(void) {
    simfs_fault_t fault = {.kind = SIMFS_FAULT_DIE, .arg = crash_steps};
    (void)hostsim_fault(&newkit_runner()->sim, HOSTSIM_PLACE_DATA, &fault);
    crash_when = TILLFAKE_NO_CRASH;
}

static void note_repeat(const page_asked *page) {
    bool again = page->from == last_page.from && page->offset == last_page.offset;
    repeats_now = again ? repeats_now + 1u : 0u;
    if (repeats_now > repeats_most) repeats_most = repeats_now;
}

static bool starts_a_pull(const page_asked *page) {
    return page->from < last_page.from || pages_now == 0 || pages_now == TILLFAKE_PASS_PAGES;
}

static void note_cut(uint32_t next) {
    if (pages_now != TILLFAKE_PASS_PAGES || next >= TILLFAKE_RECEIPTS) return;
    cut_seen = true;
    if (time_of(next) == time_of(next - 1u)) cut_equal = true;
    if (crash_when == TILLFAKE_AT_THE_CUT) crash_soon();
}

static void note_page(const page_asked *page, uint32_t start) {
    bool new_pull = starts_a_pull(page);
    note_repeat(page);
    if (new_pull && cut_seen && crash_when == TILLFAKE_AT_THE_NEXT_PULL) crash_soon();
    pages_now = new_pull ? 1u : pages_now + 1u;
    last_page = *page;
    note_cut(start + page->offset + PAGE);
}

static void put_row(core_buf_t *out, uint32_t index) {
    put(out, "{\"OperationID\":");
    core_buf_put_u64(out, number_of(index));
    put(out, ",\"OperationStatus\":\"NORMAL\",\"OperationType\":\"Sell\",\"OperationCompleteDate\":\"");
    put_time(out, time_of(index));
    put(out, "\",\"OperationCreateDate\":\"");
    put_time(out, time_of(index) - MINUTE_S);
    put(out, "\",\"OperationCashRegisterID\":2,\"OperationPayedSum\":\"14.00\"");
}

static void put_page(core_str_t form, core_buf_t *out) {
    char text[TIME_BYTES + 1];
    page_asked page = {0, 0};
    uint32_t start;
    if (value_of(form, "OperationCompleteDateFrom", text, sizeof text)) page.from = utc_in(text);
    if (value_of(form, "offset", text, sizeof text)) page.offset = number_in(text);
    start = first_from(page.from);
    note_page(&page, start);
    put(out, "{\"status\":1,\"data\":{\"TotalRecords\":");
    core_buf_put_u64(out, TILLFAKE_RECEIPTS - start);
    put(out, ",\"Data\":[");
    for (uint32_t row = 0; row < PAGE && start + page.offset + row < TILLFAKE_RECEIPTS; row++) {
        if (row > 0) put(out, ",");
        put_row(out, shown_at(&page, start + page.offset + row));
        put(out, "}");
    }
    put(out, "]}}");
}

static void put_receipt(core_str_t form, core_buf_t *out) {
    char text[TIME_BYTES + 1];
    uint32_t index = value_of(form, "OperationID", text, sizeof text) ? index_of(number_in(text)) : 0u;
    put(out, "{\"status\":1,\"data\":");
    put_row(out, index < TILLFAKE_RECEIPTS ? index : 0u);
    put(out, ",\"OperationPosCompleteDate\":\"");
    put_time(out, time_of(index));
    put(out, "\",\"OperationPayments\":[{\"PaymentPayTypeID\":1,\"PaymentSum\":\"14.00000\"}],"
             "\"OperationSaleItems\":[{\"OperationSaleItemStatus\":\"NORMAL\",\"SaleItemInventoryID\":\"INV-1001\","
             "\"OperationSaleItemPMUQuantity\":\"1.00000\",\"OperationSaleItemPrice\":\"14.00000\"}]}}");
}

static bool asks(const parity_new_asked *asked, const char *operation) {
    return core_str_eq(asked->operation, core_str_from_cstr(operation));
}

static bool serve(const parity_new_asked *asked, core_buf_t *into) {
    if (asks(asked, "login")) put(into, "{\"status\":1,\"data\":{\"session_id\":\"InventedSession02\"}}");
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

static bool keep(void *context, const rawfile_record *record) {
    money_sales_receipt receipt;
    uint32_t index;
    (void)context;
    if ((record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) || record->system != MONEY) return true;
    if (record->head.kind != MONEY_SALES_RECEIPT_SET || record->payload == NULL || record->head.len < sizeof receipt) return true;
    memcpy(&receipt, record->payload, sizeof receipt);
    index = index_of(receipt.receipt);
    if (index < TILLFAKE_RECEIPTS && receipt.status == MONEY_RECEIPT_COMPLETE) stored[index]++;
    return true;
}

parity_new_rc tillfake_run(tillfake_crash crash, uint32_t steps) {
    newkit_icash play = {.text = story, .venue = registers, .read = read_nothing, .crash_operation = "login", .serve = serve};
    parity_new_rc result;
    crash_when = crash;
    crash_steps = steps;
    pages_now = 0;
    cut_seen = false;
    cut_equal = false;
    repeats_now = 0;
    repeats_most = 0;
    last_page = (page_asked){0, 0};
    memset(stored, 0, sizeof stored);
    result = newkit_play_icash(&play);
    (void)hostsim_records(&newkit_runner()->sim, keep, NULL);
    return result;
}

uint32_t tillfake_crashes(void) {
    return newkit_runner()->crash.crashes;
}

bool tillfake_cut_between_equal_times(void) {
    return cut_equal;
}

uint32_t tillfake_longest_repeat(void) {
    return repeats_most;
}

static uint32_t count_stored(uint16_t least, uint16_t most) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < TILLFAKE_RECEIPTS; index++) count += stored[index] >= least && stored[index] <= most ? 1u : 0u;
    return count;
}

uint32_t tillfake_stored_once(void) {
    return count_stored(1, 1);
}

uint32_t tillfake_stored(void) {
    return count_stored(1, UINT16_MAX);
}

bool tillfake_said(const char *text) {
    return core_str_find(core_str_from_cstr(newkit_transcript()), core_str_from_cstr(text)) != CORE_NPOS;
}

bool tillfake_ended_with(const char *text) {
    core_str_t all = core_str_from_cstr(newkit_transcript());
    size_t end = all.len;
    if (end > 0) end--;
    while (end > 0 && all.ptr[end - 1u] != '\n') end--;
    return core_str_find((core_str_t){all.ptr + end, all.len - end}, core_str_from_cstr(text)) != CORE_NPOS;
}
