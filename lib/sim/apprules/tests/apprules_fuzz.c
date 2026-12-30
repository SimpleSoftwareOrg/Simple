#include <stdlib.h>
#include <string.h>

#include "lib/sim/apprules/tests/apprules_shop.h"

enum { PAYLOAD_MOST = 15, STEP_HEAD = 2, ORDERS = 12, END_BIT = 0x80, DIRTY = 0xA5, PRICE = 200 };

static _Alignas(APPRULES_ALIGN) unsigned char fuzz_shared[APPRULES_SHOP_MEMORY];
static _Alignas(APPRULES_ALIGN) unsigned char fuzz_open[sizeof(apprules_shop_open)];
static _Alignas(APPRULES_ALIGN) unsigned char fuzz_prices[sizeof(apprules_shop_prices)];
static apprules fuzz_together;
static apprules fuzz_alone[APPRULES_SHOP_RULES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void begin(void) {
    static unsigned char *const memory[APPRULES_SHOP_RULES] = {fuzz_open, fuzz_prices, NULL};
    apprules_config config = {.table = apprules_shop_table, .count = APPRULES_SHOP_RULES, .memory = fuzz_shared,
                              .memory_bytes = sizeof fuzz_shared};
    memset(fuzz_shared, DIRTY, sizeof fuzz_shared);
    require(apprules_init(&fuzz_together, &config));
    for (uint32_t index = 0; index < APPRULES_SHOP_RULES; index++) {
        config = (apprules_config){.table = &apprules_shop_table[index], .count = 1, .memory = memory[index],
                                   .memory_bytes = apprules_shop_table[index].memory_bytes};
        require(apprules_init(&fuzz_alone[index], &config));
    }
}

static rawfile_record record_of(const uint8_t *head, uint32_t len, uint64_t seq) {
    rawfile_record record = {.type = (rawfile_type)(head[0] >> 4u & 7u), .system = 1};
    if (record.type == 0 || record.type > RAWFILE_IMPORT) record.type = RAWFILE_EVENT;
    record.head.kind += head[0] & 3u;
    record.head.len = len;
    record.head.seq = seq;
    return record;
}

static void payload_put(unsigned char *payload, const uint8_t *data, uint32_t len) {
    memset(payload, DIRTY, PAYLOAD_MOST);
    memcpy(payload, data, len);
    if (len >= sizeof(uint32_t)) {
        uint32_t order = data[0] % ORDERS;
        memcpy(payload, &order, sizeof order);
    }
}

static void see(rawfile_record *record, const uint8_t *data, bool ends) {
    unsigned char payload[PAYLOAD_MOST];
    bool seen;
    payload_put(payload, data, record->head.len);
    record->payload = payload;
    seen = apprules_see(&fuzz_together, record);
    require(seen == (record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED));
    memset(payload + record->head.len, 0, PAYLOAD_MOST - record->head.len);
    for (uint32_t index = 0; index < APPRULES_SHOP_RULES; index++) {
        require(apprules_see(&fuzz_alone[index], record) == seen);
        if (ends) require(apprules_end(&fuzz_alone[index]));
    }
    if (ends) require(apprules_end(&fuzz_together));
}

static void check_row(const apprules_row *row, const apprules_row *alone) {
    require(row->state == alone->state && row->looked == alone->looked && row->broken == alone->broken);
    require(row->first.seq == alone->first.seq && row->first.at_end == alone->first.at_end);
    require(row->broken <= row->looked && (row->state == APPRULES_BROKEN) == (row->broken > 0));
    require((row->state == APPRULES_NOT_CHECKED) == (row->rule->check == NULL));
    require((row->state == APPRULES_HOLDS) == (row->looked > 0 && row->broken == 0));
}

static void check_end(void) {
    const apprules_row *first = apprules_first(&fuzz_together);
    require((first == NULL) == (apprules_broken(&fuzz_together) == 0));
    for (uint32_t index = 0; index < APPRULES_SHOP_RULES; index++) {
        const apprules_row *row = apprules_row_at(&fuzz_together, index);
        check_row(row, apprules_row_at(&fuzz_alone[index], 0));
        if (row->broken > 0) require(first != NULL && first->first.seq <= row->first.seq);
    }
}

static uint64_t open_orders(uint32_t count) {
    for (uint32_t order = 0; order < count; order++) {
        const uint8_t fact[sizeof(apprules_shop_fact)] = {order & UINT8_MAX, 0, 0, 0, PRICE};
        rawfile_record record = record_of(&(const uint8_t){APPRULES_SHOP_OPENED}, sizeof fact, order + 1u);
        see(&record, fact, false);
    }
    return count;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint64_t seq;
    size_t used = 1;
    if (size == 0) return 0;
    begin();
    seq = open_orders(data[0] % (APPRULES_SHOP_ORDERS + 1u));
    while (size - used >= STEP_HEAD) {
        const uint8_t *head = data + used;
        uint32_t len = head[1] <= PAYLOAD_MOST ? head[1] : sizeof(apprules_shop_fact);
        rawfile_record record;
        used += STEP_HEAD;
        if (size - used < len) break;
        seq++;
        record = record_of(head, len, seq);
        see(&record, data + used, (head[0] & END_BIT) != 0);
        used += len;
    }
    check_end();
    return 0;
}
