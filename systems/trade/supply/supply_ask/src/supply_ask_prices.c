#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/argday/argday.h"
#include "systems/trade/supply/supply_ask/src/supply_ask_glue.h"

enum { LATEST_DAY = 47481 };

static const char *const submit_keys[] = {"supplier", "effective", "rows"};
static const char *const prices_keys[] = {"supplier", "code", "offset"};

static const args_field effective_field = {.name = "effective", .missing = "effective: required; give a day as YYYY-MM-DD.",
                                           .wrong = "effective: give a day as YYYY-MM-DD.", .bad = "effective: give a day from 2000 to 2099."};
static const args_field code_field = {.name = "code", .wrong = "code: give 1 to 24 bytes of text without line breaks.",
                                      .bad = "code: give 1 to 24 bytes of text without line breaks.", .low = 1, .high = SUPPLY_CODE_BYTES};

typedef struct supply_ask_kept {
    const supply_supplier *supplier;
    const supply_price_row *rows;
    uint32_t count;
    uint32_t kept;
    int32_t effective;
    uint32_t reserved;
} supply_ask_kept;

static bool known(const supply_ask_kept *kept, const supply_price_row *row) {
    return supply_book_article(kept->supplier, row->code) != NULL;
}

static void fill_kept(rows *builder, const void *subject) {
    const supply_ask_kept *kept = subject;
    supply_ask_line(builder, "Prices kept: ");
    rows_unsigned(builder, SUPPLY_ASK_KEY_NUMBER, kept->kept);
    rows_literal(builder, " of ");
    rows_unsigned(builder, SUPPLY_ASK_KEY_NUMBER, kept->count);
    rows_literal(builder, ", effective ");
    supply_ask_day(builder, kept->effective);
    rows_literal(builder, ", for ");
    supply_ask_chars(builder, kept->supplier->name, sizeof kept->supplier->name);
    rows_literal(builder, ".\n");
    for (uint32_t index = 0; index < kept->count; index++) {
        if (known(kept, &kept->rows[index])) continue;
        supply_ask_line(builder, "Not an article of this supplier, not kept: ");
        supply_ask_chars(builder, kept->rows[index].code, sizeof kept->rows[index].code);
        rows_literal(builder, "\n");
    }
}

static void emit_kept(const supply_ask_run *run, const supply_ask_kept *kept) {
    supply_prices_set event = {.source = SUPPLY_SOURCE_LIST, .count = core_at_most_u8(kept->kept, SUPPLY_ROWS_MAX),
                               .effective = kept->effective};
    unsigned char *tail = NULL;
    uint32_t used = 0;
    memcpy(event.eik, kept->supplier->eik, sizeof event.eik);
    tail = supply_ask_emit_prices_set(run->out, &event, kept->kept * SUPPLY_ASK_ROW_BYTES);
    if (tail == NULL) return;
    for (uint32_t index = 0; index < kept->count; index++) {
        if (!known(kept, &kept->rows[index])) continue;
        memcpy(tail + (size_t)used * SUPPLY_ASK_ROW_BYTES, &kept->rows[index], SUPPLY_ASK_ROW_BYTES);
        used++;
    }
    ev_commit(run->out);
}

void supply_ask_submit_prices(const supply_ask_run *run) {
    char eik[SUPPLY_EIK_BYTES] = {0};
    supply_ask_kept kept = {.rows = run->scratch->rows};
    supply_ask_known(run, submit_keys, sizeof submit_keys / sizeof submit_keys[0]);
    kept.supplier = supply_ask_supplier(run, eik);
    if (argday_day_2000(run->reader, &effective_field, &kept.effective) != ARGS_FAILED) kept.count = supply_ask_read_rows(run);
    for (uint32_t index = 0; !args_failing(run->reader) && index < kept.count; index++) {
        if (known(&kept, &kept.rows[index])) kept.kept++;
    }
    if (!args_failing(run->reader) && kept.kept == 0u) {
        args_fail(run->reader, "rows: none of the codes is an article of this supplier; add them with set_article first.");
    }
    if (supply_ask_refused(run) || supply_ask_nobody(run)) return;
    emit_kept(run, &kept);
    supply_ask_reply(run, fill_kept, &kept, 0);
}

static void fill_left(rows *builder, uint32_t prices) {
    supply_ask_line(builder, "  Older prices no longer kept: up to ");
    rows_unsigned(builder, SUPPLY_ASK_KEY_NUMBER, prices);
    rows_literal(builder, "\n");
}

static void fill_history(rows *builder, const void *subject) {
    const supply_article *article = subject;
    uint32_t count = article->price_count < SUPPLY_KEEP_PRICES ? article->price_count : SUPPLY_KEEP_PRICES;
    supply_ask_line(builder, "");
    supply_ask_chars(builder, article->code, sizeof article->code);
    rows_literal(builder, " | ");
    supply_ask_chars(builder, article->name, sizeof article->name);
    rows_literal(builder, " | ");
    supply_ask_pack(builder, article->pack_milli, article->unit);
    rows_literal(builder, "\n");
    if (count == 0u) supply_ask_line(builder, "No prices yet.\n");
    for (uint32_t index = 0; index < count; index++) {
        supply_ask_line(builder, "  ");
        supply_ask_price(builder, &article->prices[index]);
        rows_literal(builder, "\n");
    }
    if (article->prices_left > 0u) fill_left(builder, article->prices_left);
}

static void fill_latest(rows *builder, const supply_article *article) {
    supply_ask_line(builder, "");
    supply_ask_chars(builder, article->code, sizeof article->code);
    rows_literal(builder, " | ");
    supply_ask_chars(builder, article->name, sizeof article->name);
    rows_literal(builder, " | ");
    supply_ask_price(builder, supply_book_price_on(article, LATEST_DAY));
    rows_literal(builder, "\n");
}

void supply_ask_prices(const supply_ask_run *run) {
    char eik[SUPPLY_EIK_BYTES] = {0};
    char code[SUPPLY_CODE_BYTES] = {0};
    const supply_article *article = NULL;
    supply_ask_page page = {.fill = fill_latest, .none = "No prices yet; submit them with submit_prices.\n", .priced_only = true};
    supply_ask_known(run, prices_keys, sizeof prices_keys / sizeof prices_keys[0]);
    page.supplier = supply_ask_supplier(run, eik);
    supply_ask_text(run->reader, &code_field, code, sizeof code);
    page.offset = supply_ask_offset(run);
    if (!args_failing(run->reader) && code[0] != 0) {
        article = supply_book_article(page.supplier, code);
        if (article == NULL) args_fail(run->reader, "code: the supplier has no article with this code.");
    }
    if (supply_ask_refused(run)) return;
    if (article != NULL) supply_ask_reply(run, fill_history, article, 0);
    if (article == NULL) supply_ask_reply(run, supply_ask_fill_page, &page, 0);
}
