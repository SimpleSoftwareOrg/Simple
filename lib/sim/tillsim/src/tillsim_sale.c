#include <stddef.h>

#include "lib/sim/tillsim/src/tillsim_internal.h"

enum { UNITS_IN_CENT = 1000, UNITS_FOR_PERCENT = 10, WHOLE_PERCENT = 100, MOST_PRICE_CENTS = 99999999 };
enum { PRINT_LEAST_MS = 1000, PRINT_MOST_MS = 2500 };

tillsim_sale *tillsim_sale_at(tillsim *till, uint32_t number) {
    if (number == 0 || number > till->sale_count || number > TILLSIM_SALES) return NULL;
    return &till->sales[number - 1];
}

const tillsim_sale *tillsim_find(const tillsim *till, uint32_t sale) {
    if (sale == 0 || sale > till->sale_count || sale > TILLSIM_SALES) return NULL;
    return &till->sales[sale - 1];
}

static int64_t round_units(int64_t units) {
    return (units + UNITS_IN_CENT / 2) / UNITS_IN_CENT;
}

int64_t tillsim_total(const tillsim *till, const tillsim_sale *sale) {
    int64_t all_units = 0;
    int64_t cents = 0;
    for (uint32_t index = 0; index < TILLSIM_LINES && index < sale->lines; index++) {
        const tillsim_line *line = &sale->line[index];
        int64_t units = line->price_cents * UNITS_FOR_PERCENT * (WHOLE_PERCENT - line->percent_off) * line->pieces;
        if (line->removed) continue;
        all_units += units;
        cents += round_units(units);
    }
    return till->rounds_once ? round_units(all_units) : cents;
}

static bool is_open(const tillsim_sale *sale) {
    return sale != NULL && sale->receipts == 0 && (sale->state == TILLSIM_TEMP || sale->state == TILLSIM_POS_OPEN);
}

static uint8_t open_sale(tillsim *till, const tillsim_call *call, tillsim_answer *answer) {
    tillsim_sale *sale = NULL;
    if (till->sale_count >= TILLSIM_SALES) return TILLSIM_REFUSED;
    till->sale_count++;
    sale = &till->sales[till->sale_count - 1];
    sale->number = till->sale_count;
    sale->reference = call->reference;
    sale->seller = call->seller;
    sale->state = TILLSIM_TEMP;
    till->counts.opened++;
    answer->sale = sale->number;
    return TILLSIM_DONE;
}

static uint8_t add_line(tillsim *till, const tillsim_call *call, tillsim_answer *answer) {
    tillsim_sale *sale = tillsim_sale_at(till, call->sale);
    if (!is_open(sale) || sale->lines >= TILLSIM_LINES) return TILLSIM_REFUSED;
    if (call->pieces == 0 || call->price_cents <= 0 || call->price_cents > MOST_PRICE_CENTS || call->percent_off >= WHOLE_PERCENT) return TILLSIM_REFUSED;
    till->last_line++;
    sale->line[sale->lines] = (tillsim_line){.number = till->last_line, .product = call->product, .price_cents = call->price_cents,
                                             .pieces = call->pieces, .percent_off = call->percent_off};
    sale->lines++;
    answer->line = till->last_line;
    return TILLSIM_DONE;
}

static uint8_t remove_line(tillsim *till, const tillsim_call *call, tillsim_answer *answer) {
    tillsim_sale *sale = tillsim_sale_at(till, call->sale);
    if (!is_open(sale)) return TILLSIM_REFUSED;
    for (uint32_t index = 0; index < sale->lines; index++) {
        if (sale->line[index].number != call->line || sale->line[index].removed) continue;
        sale->line[index].removed = true;
        answer->line = call->line;
        return TILLSIM_DONE;
    }
    return TILLSIM_REFUSED;
}

static uint8_t close_sale(tillsim *till, const tillsim_event *event, tillsim_answer *answer) {
    tillsim_sale *sale = tillsim_sale_at(till, event->call.sale);
    tillsim_event print = {.call = event->call, .kind = TILLSIM_PRINTS, .fault = event->fault};
    if (sale == NULL || sale->state == TILLSIM_DELETED || tillsim_total(till, sale) <= 0) return TILLSIM_REFUSED;
    if (event->call.way != TILLSIM_CARD && event->call.way != TILLSIM_CASH) return TILLSIM_REFUSED;
    if (event->fault == TILLSIM_CARD_REFUSED) return TILLSIM_REFUSED;
    answer->sale = sale->number;
    sale->way = event->call.way;
    if (sale->receipts == 0) sale->state = TILLSIM_FOR_DOWNLOAD;
    print.due_ms = event->due_ms + tillsim_between(till, PRINT_LEAST_MS, PRINT_MOST_MS);
    if (event->fault == TILLSIM_PRINTS_LATE) print.due_ms += TILLSIM_LATE_PRINT_MS;
    tillsim_plan(till, &print);
    return TILLSIM_DONE;
}

static void print_now(tillsim *till, tillsim_sale *sale, int64_t now_ms) {
    int64_t cents = tillsim_total(till, sale);
    if (sale->state == TILLSIM_DELETED) return;
    till->last_receipt++;
    till->counts.printed++;
    till->counts.printed_cents += cents;
    if (sale->way == TILLSIM_CARD) {
        till->counts.charged++;
        till->counts.charged_cents += cents;
    }
    sale->receipts++;
    sale->receipt = till->last_receipt;
    sale->printed_ms = now_ms;
    sale->state = TILLSIM_NORMAL;
}

void tillsim_print(tillsim *till, const tillsim_event *event) {
    tillsim_sale *sale = tillsim_sale_at(till, event->call.sale);
    if (sale == NULL) return;
    if (event->fault == TILLSIM_NO_NUMBER) sale->hides_number = true;
    if (till->is_off) {
        sale->jobs++;
        return;
    }
    print_now(till, sale, event->due_ms);
}

void tillsim_switch(tillsim *till, int64_t now_ms, bool is_on) {
    tillsim_run(till, now_ms);
    till->is_off = !is_on;
    for (uint32_t index = 0; is_on && index < till->sale_count; index++) {
        for (; till->sales[index].jobs > 0; till->sales[index].jobs--) print_now(till, &till->sales[index], now_ms);
    }
}

bool tillsim_set_state(tillsim *till, uint32_t sale, uint8_t state) {
    tillsim_sale *found = tillsim_sale_at(till, sale);
    if (found == NULL || state < TILLSIM_TEMP || state >= TILLSIM_STATES) return false;
    if (state == TILLSIM_DELETED && found->receipts != 0) return false;
    found->state = state;
    return true;
}

uint32_t tillsim_old_sale(tillsim *till, uint32_t reference, int64_t price_cents, int64_t printed_ms) {
    tillsim_answer answer = {0};
    tillsim_call call = {.reference = reference, .price_cents = price_cents, .pieces = 1, .way = TILLSIM_CASH};
    if (open_sale(till, &call, &answer) != TILLSIM_DONE) return 0;
    call.sale = answer.sale;
    if (add_line(till, &call, &answer) != TILLSIM_DONE) return 0;
    till->sales[call.sale - 1].way = TILLSIM_CASH;
    print_now(till, &till->sales[call.sale - 1], printed_ms);
    return call.sale;
}

static bool is_wanted(const tillsim_sale *sale, const tillsim_call *call) {
    if (call->sale != 0) return sale->number == call->sale;
    return sale->reference == call->reference && (call->all_states || sale->state == TILLSIM_NORMAL);
}

static uint8_t look(const tillsim *till, const tillsim_call *call, tillsim_answer *answer) {
    for (uint32_t index = 0; index < TILLSIM_SALES && index < till->sale_count; index++) {
        const tillsim_sale *sale = &till->sales[index];
        if (!is_wanted(sale, call)) continue;
        answer->hits++;
        if (answer->hits > 1) continue;
        answer->sale = sale->number;
        answer->reference = sale->reference;
        answer->seller = sale->seller;
        answer->state = sale->state;
        answer->total_cents = tillsim_total(till, sale);
        answer->printed_ms = sale->printed_ms;
        if (sale->receipts == 0 || sale->hides_number) continue;
        answer->receipt = sale->receipt;
        answer->fiscal_device = TILLSIM_FISCAL_DEVICE;
    }
    if (answer->hits == 0) return TILLSIM_NOT_FOUND;
    return TILLSIM_DONE;
}

void tillsim_serve(tillsim *till, const tillsim_event *event, tillsim_answer *answer) {
    uint8_t result = TILLSIM_REFUSED;
    if (event->call.act == TILLSIM_OPEN) result = open_sale(till, &event->call, answer);
    if (event->call.act == TILLSIM_ADD) result = add_line(till, &event->call, answer);
    if (event->call.act == TILLSIM_REMOVE) result = remove_line(till, &event->call, answer);
    if (event->call.act == TILLSIM_CLOSE) result = close_sale(till, event, answer);
    if (event->call.act == TILLSIM_LOOK) result = look(till, &event->call, answer);
    answer->result = result;
}
