#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/money/money/sales/src/sales_glue.h"
#include "systems/money/money/sales/tests/sales_direct.h"

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    direct_sink *sink = out->host;
    uint32_t index = sink->reserves++;
    if (index >= DIRECT_RECORDS || length > DIRECT_RECORD_BYTES) return NULL;
    sink->kinds[index] = kind;
    sink->lengths[index] = length;
    return sink->bytes[index];
}

static void direct_commit(ev_out *out) {
    direct_sink *sink = out->host;
    sink->commits++;
}

static const ev_out_ops direct_out_ops = {.reserve = direct_reserve, .commit = direct_commit};

static void run_at(const money_sales_shared_sales *part, const ev_head *head, const void *payload, direct_sink *sink) {
    ev_view_read reads[1] = {{.state = part, .bytes = sizeof *part}};
    ev_view view = {.reads = reads, .read_count = 1, .system = 2};
    ev_out out = {.ops = &direct_out_ops, .host = sink};
    memset(sink, 0, sizeof *sink);
    if (head->kind == MONEY_SALES_PUT_RECEIPT) {
        sales_on_put_receipt(&view, head, payload, &out);
    } else if (head->kind == MONEY_SALES_PUT_TAKEN_UP_TO) {
        sales_on_put_taken_up_to(&view, head, payload, &out);
    } else if (head->kind == MONEY_SALES_PUT_NIGHT_INCOME) {
        sales_on_put_night_income(&view, head, payload, &out);
    }
}

static void run(const money_sales_shared_sales *part, uint16_t kind, const void *payload, direct_sink *sink) {
    ev_head head = {.kind = kind, .seq = 1, .time_us = INT64_MIN};
    run_at(part, &head, payload, sink);
}

void direct_put(const money_sales_shared_sales *part, const money_sales_receipt *receipt, direct_sink *sink) {
    run(part, MONEY_SALES_PUT_RECEIPT, receipt, sink);
}

void direct_income(const money_sales_shared_sales *part, const money_sales_night_income *income, int64_t time_us,
                   direct_sink *sink) {
    ev_head head = {.kind = MONEY_SALES_PUT_NIGHT_INCOME, .seq = 1, .time_us = time_us};
    run_at(part, &head, income, sink);
}

void direct_mark(const money_sales_shared_sales *part, int64_t up_to_utc, direct_sink *sink) {
    money_sales_mark mark = {.up_to_utc = up_to_utc};
    run(part, MONEY_SALES_PUT_TAKEN_UP_TO, &mark, sink);
}

void direct_fold(money_sales_shared_sales *part, uint16_t kind, const void *bytes, uint32_t length) {
    const ev_selector *selector = &money_sales_shared_module.selectors[0];
    ev_head head = {.len = length, .kind = kind};
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind == kind) fold->fold(part, &head, bytes);
    }
}

void direct_fold_outputs(money_sales_shared_sales *part, const direct_sink *sink) {
    for (uint32_t index = 0; index < sink->commits && index < DIRECT_RECORDS; index++) {
        direct_fold(part, sink->kinds[index], sink->bytes[index], sink->lengths[index]);
    }
}

bool direct_outputs_valid(const direct_sink *sink) {
    if (sink->reserves != sink->commits || sink->commits > DIRECT_RECORDS) return false;
    for (uint32_t index = 0; index < sink->commits; index++) {
        const ev_entry *entry = evcat_entry(&money_catalog, sink->kinds[index]);
        if (entry == NULL || evcat_layout(entry, sink->bytes[index], sink->lengths[index]) != EVCAT_VALID) return false;
        if (evcat_values(entry, sink->bytes[index], sink->lengths[index]) != EVCAT_VALID) return false;
    }
    return true;
}

uint32_t direct_count_of(const direct_sink *sink, uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < sink->commits && index < DIRECT_RECORDS; index++) {
        found += sink->kinds[index] == kind ? 1u : 0u;
    }
    return found;
}
