#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/argtext/argtext.h"
#include "systems/trade/supply/supply_ask/src/supply_ask_glue.h"

enum { LATEST_DAY = 47481 };

static const char *const list_keys[] = {"supplier", "offset"};
static const char *const set_keys[] = {"supplier", "code", "name", "unit", "pack", "stock"};

static const args_field code_field = {.name = "code", .missing = "code: required.",
                                      .wrong = "code: give 1 to 24 bytes of text without line breaks.",
                                      .bad = "code: give 1 to 24 bytes of text without line breaks.", .low = 1, .high = SUPPLY_CODE_BYTES};
static const args_field name_field = {.name = "name", .missing = "name: required.",
                                      .wrong = "name: give 1 to 48 bytes of text without line breaks.",
                                      .bad = "name: give 1 to 48 bytes of text without line breaks.", .low = 1, .high = SUPPLY_NAME_BYTES};
static const args_field unit_field = {.name = "unit", .missing = "unit: required; give ml or piece.",
                                      .wrong = "unit: give ml or piece.", .bad = "unit: give ml or piece."};
static const args_field stock_field = {.name = "stock", .wrong = "stock: give a POS product id such as 201.",
                                       .bad = "stock: give a POS product id such as 201."};
static const supply_ask_rule pack_rule = {.name = "pack", .missing = "pack: required.",
                                          .wrong = "pack: give a number above 0, at most 100000, with at most three decimals.",
                                          .low = 1, .high = SUPPLY_PACK_MILLI_MAX, .whole = 6, .decimals = 3};

static supply_article_set facts_of(const supply_article *article) {
    supply_article_set facts = {.unit = article->unit, .pack_milli = article->pack_milli, .stock = article->stock};
    memcpy(facts.code, article->code, sizeof facts.code);
    memcpy(facts.name, article->name, sizeof facts.name);
    return facts;
}

static void fill_facts(rows *builder, const supply_article_set *article) {
    supply_ask_chars(builder, article->code, sizeof article->code);
    rows_literal(builder, " | ");
    supply_ask_chars(builder, article->name, sizeof article->name);
    rows_literal(builder, " | ");
    supply_ask_pack(builder, article->pack_milli, article->unit);
    rows_literal(builder, " | stock ");
    if (article->stock == 0u) rows_literal(builder, "none");
    if (article->stock != 0u) rows_unsigned(builder, SUPPLY_ASK_KEY_NUMBER, article->stock);
}

static void fill_article(rows *builder, const supply_article *article) {
    const supply_article_set facts = facts_of(article);
    rows_begin(builder, SUPPLY_ASK_SHAPE_LINE);
    fill_facts(builder, &facts);
    rows_literal(builder, " | ");
    supply_ask_price(builder, supply_book_price_on(article, LATEST_DAY));
    rows_literal(builder, "\n");
}

void supply_ask_articles(const supply_ask_run *run) {
    char eik[SUPPLY_EIK_BYTES] = {0};
    supply_ask_page page = {.fill = fill_article, .none = "No articles; add them with set_article.\n"};
    supply_ask_known(run, list_keys, sizeof list_keys / sizeof list_keys[0]);
    page.supplier = supply_ask_supplier(run, eik);
    page.offset = supply_ask_offset(run);
    if (supply_ask_refused(run)) return;
    supply_ask_reply(run, supply_ask_fill_page, &page, 0);
}

static void read_unit(args_reader *reader, uint8_t *unit) {
    core_str_t word = {NULL, 0};
    if (args_string(reader, &unit_field, &word) != ARGS_GIVEN) return;
    if (core_str_eq(word, core_str_from_cstr("ml"))) *unit = SUPPLY_UNIT_ML;
    if (core_str_eq(word, core_str_from_cstr("piece")) || core_str_eq(word, core_str_from_cstr("pieces"))) *unit = SUPPLY_UNIT_PIECE;
    if (*unit == 0u) args_fail(reader, unit_field.bad);
}

static void read_numbers(args_reader *reader, supply_article_set *event) {
    int64_t pack = 0;
    uint64_t stock = 0;
    supply_ask_scaled(reader, &pack_rule, &pack);
    if (!core_narrow_i32(pack, &event->pack_milli)) args_fail(reader, pack_rule.wrong);
    if (argtext_product_id(reader, &stock_field, &stock) == ARGS_GIVEN && !core_narrow_u32(stock, &event->stock)) {
        args_fail(reader, stock_field.bad);
    }
}

static void fill_set(rows *builder, const void *subject) {
    supply_ask_line(builder, "Article set: ");
    fill_facts(builder, subject);
    rows_literal(builder, "\n");
}

static void room_holds(const supply_ask_run *run, const supply_supplier *supplier, const supply_article_set *event) {
    if (args_failing(run->reader) || supply_book_article(supplier, event->code) != NULL) return;
    if (supplier->article_count >= SUPPLY_KEEP_ARTICLES) args_fail(run->reader, "the supplier has 512 articles, the most kept.");
}

void supply_ask_set_article(const supply_ask_run *run) {
    supply_article_set event;
    const supply_supplier *supplier = NULL;
    memset(&event, 0, sizeof event);
    supply_ask_known(run, set_keys, sizeof set_keys / sizeof set_keys[0]);
    supplier = supply_ask_supplier(run, event.eik);
    supply_ask_text(run->reader, &code_field, event.code, sizeof event.code);
    supply_ask_text(run->reader, &name_field, event.name, sizeof event.name);
    read_unit(run->reader, &event.unit);
    read_numbers(run->reader, &event);
    room_holds(run, supplier, &event);
    if (supply_ask_refused(run) || supply_ask_nobody(run)) return;
    supply_ask_emit_article_set(run->out, &event);
    supply_ask_reply(run, fill_set, &event, 0);
}
