#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/costs/costs.h"
#include "systems/factory_crew/work/costs/costs_header.h"

static bool contains_word(const char *text, size_t len, const char *word) {
    size_t word_len = strlen(word);
    if (word_len > len) return false;
    for (size_t offset = 0; offset + word_len <= len; offset++) {
        if (memcmp(text + offset, word, word_len) == 0) return true;
    }
    return false;
}

static bool is_bad_name(const char *text, size_t len) {
    static const char *const banned[] = {"total_cost", "combined", "blended", "mixed", "sum_all", "weight", "score"};
    for (size_t index = 0; index < sizeof banned / sizeof banned[0]; index++) {
        if (contains_word(text, len, banned[index])) return true;
    }
    return false;
}

static uint32_t unit_count(const char *stmt, size_t len) {
    uint32_t units = 0;
    if (contains_word(stmt, len, "token")) units++;
    if (contains_word(stmt, len, "price")) units++;
    if (contains_word(stmt, len, "money")) units++;
    if (contains_word(stmt, len, "share")) units++;
    return units;
}

static bool is_space(char chr) {
    return chr == ' ' || chr == '\t' || chr == '\n' || chr == '\r';
}

static size_t skip_spaces(const char *text, size_t len, size_t offset) {
    while (offset < len && is_space(text[offset])) offset++;
    return offset;
}

static bool starts_with_text(const char *text, size_t len, const char *prefix) {
    size_t plen = strlen(prefix);
    return len >= plen && memcmp(text, prefix, plen) == 0;
}

static bool starts_with_type(const char *text, size_t len, const char *type_name) {
    size_t tlen = strlen(type_name);
    return len > tlen && memcmp(text, type_name, tlen) == 0 && is_space(text[tlen]);
}

static bool has_scalar_return(const char *stmt, size_t len) {
    static const char *const types[] = {"uint64_t", "uint32_t", "int64_t", "int32_t",
                                        "size_t",   "int",      "double",  "float"};
    size_t pos = skip_spaces(stmt, len, 0);
    for (size_t index = 0; index < sizeof types / sizeof types[0]; index++) {
        if (starts_with_type(stmt + pos, len - pos, types[index])) return true;
    }
    return false;
}

static bool is_struct_field(const char *stmt, size_t len, bool in_struct) {
    size_t pos = skip_spaces(stmt, len, 0);
    if (!in_struct || pos >= len) return false;
    if (contains_word(stmt + pos, len - pos, "(")) return false;
    if (starts_with_text(stmt + pos, len - pos, "typedef ")) return false;
    if (starts_with_text(stmt + pos, len - pos, "_Static_assert")) return false;
    return true;
}

static bool is_scalar_fn(const char *stmt, size_t len) {
    return has_scalar_return(stmt, len) && contains_word(stmt, len, "(") && contains_word(stmt, len, ")");
}

static bool stmt_is_clean(const char *stmt, size_t len, uint32_t depth, bool in_struct) {
    if (depth == 0 && is_scalar_fn(stmt, len) && unit_count(stmt, len) >= 2) return false;
    if (is_struct_field(stmt, len, in_struct) && unit_count(stmt, len) >= 2) return false;
    return true;
}

static bool in_struct_at(uint32_t struct_mask, uint32_t depth) {
    return depth > 0 && depth <= 32 && ((struct_mask >> (depth - 1u)) & 1u) != 0;
}

static uint32_t mark_brace_open(uint32_t struct_mask, uint32_t depth, const char *head, size_t len) {
    uint32_t bit = depth < 32 ? (UINT32_C(1) << depth) : 0;
    if (contains_word(head, len, "struct ")) return struct_mask | bit;
    return struct_mask & ~bit;
}

static bool header_passes(const char *text, size_t len) {
    size_t start = 0;
    uint32_t depth = 0;
    uint32_t struct_mask = 0;
    if (is_bad_name(text, len)) return false;
    for (size_t index = 0; index < len; index++) {
        char chr = text[index];
        if (chr == '{') {
            struct_mask = mark_brace_open(struct_mask, depth, text + start, index - start);
            depth++;
            start = index + 1;
            continue;
        }
        if (chr != ';' && chr != '}') continue;
        if (!stmt_is_clean(text + start, index - start, depth, in_struct_at(struct_mask, depth))) return false;
        if (chr == '}' && depth > 0) depth--;
        start = index + 1;
    }
    return start >= len || stmt_is_clean(text + start, len - start, depth, in_struct_at(struct_mask, depth));
}

static void check_rejected_samples(ctest_t *test) {
    const char *fake = "uint64_t costs_sum_two(uint64_t tokens, uint64_t money_paid);\n";
    const char *multiline = "uint64_t costs_sum_two(\n    uint64_t tokens, uint64_t money_paid);\n";
    const char *bad_field = "typedef struct bad_view {\n    uint64_t tokens_and_money;\n} bad_view;\n";
    const char *bad_name = "uint64_t costs_total_cost(uint64_t run);\n";
    CHECK(test, !header_passes(fake, strlen(fake)));
    CHECK(test, !header_passes(multiline, strlen(multiline)));
    CHECK(test, !header_passes(bad_field, strlen(bad_field)));
    CHECK(test, !header_passes(bad_name, strlen(bad_name)));
}

static void t_r9_there_is_no_sum(ctest_t *test) {
    const char *text = (const char *)costs_header;
    CHECK(test, costs_header_len > 0);
    CHECK(test, contains_word(text, costs_header_len, "extern const ev_module costs_module;"));
    CHECK(test, contains_word(text, costs_header_len, "uint64_t list_price;"));
    CHECK(test, contains_word(text, costs_header_len, "uint64_t money_paid;"));
    CHECK(test, contains_word(text, costs_header_len, "share_ppm;"));
    CHECK(test, header_passes(text, costs_header_len));
    check_rejected_samples(test);
}

CTEST_SUITE("costs_r9", {"r9_there_is_no_sum", t_r9_there_is_no_sum})
