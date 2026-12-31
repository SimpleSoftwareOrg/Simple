#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/view/words/words.h"
#include "systems/money/bank/view_card/src/view_card_glue.h"
#include "systems/money/bank/view_card/src/view_card_sheet_part.h"

enum { CHECK_TIMES_BYTES = 64 };

static const char *bank_state_word(const view_card_sheet_read *read, const cardpay_match *match) {
    if (match->viva_whole == 0) return "old";
    if (money_bank_taken_up_to(read->bank) <= 0) return "unread";
    return match->viva_final == 0 ? "late" : "ok";
}

static const char *full_state_word(const money_sales_shared_night *fiscal, const cardpay_match *match) {
    if (fiscal == NULL || fiscal->source == MONEY_SOURCE_NONE) return "none";
    if (fiscal->open > 0) return "open";
    return match->truncated != 0 ? "cut" : "ok";
}

static const char *till_state_word(const view_card_sheet_read *read, const cardpay_match *match) {
    const money_sales_shared_night *fiscal = money_sales_shared_night_of(read->sales, read->night);
    if (fiscal != NULL && fiscal->source == MONEY_SOURCE_TOTALS) return "totals_only";
    if (match->fiscal_whole == 0) return "old";
    if (money_sales_shared_taken_up_to(read->sales) <= 0) return "unread";
    return match->fiscal_final == 0 ? "late" : full_state_word(fiscal, match);
}

static int64_t sample_utc_of(const cardpay_match *match, uint16_t index, bool missing) {
    if (missing) {
        uint32_t sales = match->viva_sales > CARDPAY_NIGHT_SALES_MAX ? (uint32_t)CARDPAY_NIGHT_SALES_MAX : match->viva_sales;
        return index < sales && match->viva[index] != NULL ? match->viva[index]->ins_utc : 0;
    }
    uint32_t receipts = match->fiscal_receipts > CARDPAY_NIGHT_RECEIPTS_MAX ? (uint32_t)CARDPAY_NIGHT_RECEIPTS_MAX
                                                                            : match->fiscal_receipts;
    return index < receipts && match->fiscal[index] != NULL ? match->fiscal[index]->complete_utc : 0;
}

static void sort_sample_times(const cardpay_match *match, const view_card_group *group, bool missing,
                              int64_t sorted[VIEW_CARD_GROUP_TIMES_MAX]) {
    uint16_t count = group->sample_count > VIEW_CARD_GROUP_TIMES_MAX ? (uint16_t)VIEW_CARD_GROUP_TIMES_MAX
                                                                     : group->sample_count;
    for (uint16_t slot = 0; slot < count; slot++) {
        int64_t utc = sample_utc_of(match, group->sample[slot], missing);
        uint16_t inner = slot;
        while (inner > 0 && sorted[inner - 1u] > utc) {
            sorted[inner] = sorted[inner - 1u];
            inner--;
        }
        sorted[inner] = utc;
    }
}

static core_str_t format_group_times(const cardpay_match *match, const view_card_group *group, bool missing,
                                     char place[CHECK_TIMES_BYTES]) {
    int64_t sorted[VIEW_CARD_GROUP_TIMES_MAX] = {0};
    char clock[WORDS_CLOCK_BYTES];
    core_buf_t out;
    uint16_t count = group->sample_count > VIEW_CARD_GROUP_TIMES_MAX ? (uint16_t)VIEW_CARD_GROUP_TIMES_MAX
                                                                     : group->sample_count;
    sort_sample_times(match, group, missing, sorted);
    if (!core_buf_init(&out, place, CHECK_TIMES_BYTES)) return (core_str_t){0};
    for (uint16_t slot = 0; slot < count; slot++) {
        size_t bytes = words_clock_text(view_card_sheet_clamped_moment(sorted[slot]), VIEW_CARD_UTC_OFFSET_S,
                                        clock, sizeof clock);
        if (slot > 0) core_buf_put_str(&out, core_str_from_cstr(", "));
        core_buf_put(&out, clock, bytes);
    }
    if (group->times_count > count) core_buf_put_str(&out, core_str_from_cstr(", ..."));
    return core_buf_overflow(&out) ? (core_str_t){0} : core_buf_str(&out);
}

static void put_check_head(rows *builder, const view_card_sheet_read *read, const cardpay_match *match) {
    char date[WORDS_DATE_BYTES];
    bool both_whole = match->viva_whole != 0 && match->fiscal_whole != 0;
    bool both_final = match->viva_final != 0 && match->fiscal_final != 0;
    rows_begin(builder, VIEW_CARD_SHEET_ROW_NIGHT);
    rows_text(builder, VIEW_CARD_CHECK_KEY_ID, (core_str_t){date, words_date_text(read->night, date, sizeof date)});
    rows_signed(builder, VIEW_CARD_CHECK_KEY_DAY, read->night);
    rows_unsigned(builder, VIEW_CARD_CHECK_KEY_WHOLE, both_whole ? 1u : 0u);
    rows_unsigned(builder, VIEW_CARD_CHECK_KEY_FINAL, both_final ? 1u : 0u);
    rows_text(builder, VIEW_CARD_CHECK_KEY_BANK_STATE, core_str_from_cstr(bank_state_word(read, match)));
    rows_text(builder, VIEW_CARD_CHECK_KEY_TILL_STATE, core_str_from_cstr(till_state_word(read, match)));
}

static uint32_t more_groups(uint32_t count) {
    return count > VIEW_CARD_SHEET_GROUPS_MAX ? count - (uint32_t)VIEW_CARD_SHEET_GROUPS_MAX : 0u;
}

static void put_check_gaps(rows *builder, const cardpay_match *match, uint32_t missing_groups, uint32_t extra_groups) {
    bool truncated = match->truncated != 0;
    uint32_t missing_more = more_groups(missing_groups);
    uint32_t extra_more = more_groups(extra_groups);
    rows_unsigned(builder, VIEW_CARD_CHECK_KEY_MISSING_CUT, truncated || missing_more > 0u ? 1u : 0u);
    rows_unsigned(builder, VIEW_CARD_CHECK_KEY_EXTRA_CUT, truncated || extra_more > 0u ? 1u : 0u);
    rows_unsigned(builder, VIEW_CARD_CHECK_KEY_TRUNCATED, truncated ? 1u : 0u);
    rows_unsigned(builder, VIEW_CARD_CHECK_KEY_MISSING_MORE, missing_more);
    rows_unsigned(builder, VIEW_CARD_CHECK_KEY_EXTRA_MORE, extra_more);
}

static void put_check_group(rows *builder, const cardpay_match *match, const view_card_group *group, uint16_t shape) {
    char identity[VIEW_CARD_GROUP_ID_BYTES];
    char times[CHECK_TIMES_BYTES];
    size_t identity_bytes = view_card_sheet_cents_id(group->cents, identity);
    bool missing = shape == VIEW_CARD_SHEET_ROW_MISSING;
    rows_begin(builder, shape);
    rows_text(builder, VIEW_CARD_CHECK_KEY_GROUP_ID, (core_str_t){identity, identity_bytes});
    rows_cents(builder, VIEW_CARD_CHECK_KEY_GROUP_CENTS, group->cents);
    rows_unsigned(builder, VIEW_CARD_CHECK_KEY_GROUP_COUNT, group->times_count);
    rows_text(builder, VIEW_CARD_CHECK_KEY_GROUP_TIMES, format_group_times(match, group, missing, times));
}

static void put_check_list(rows *builder, const cardpay_match *match, const view_card_groups *groups, uint16_t shape) {
    uint32_t shown = groups->count > VIEW_CARD_SHEET_GROUPS_MAX ? (uint32_t)VIEW_CARD_SHEET_GROUPS_MAX : groups->count;
    for (uint32_t index = 0; index < shown; index++) put_check_group(builder, match, &groups->items[index], shape);
    if (groups->count > shown) rows_rest(builder, shape, groups->count - shown);
}

static void missing_payments(view_card_groups *groups, const cardpay_match *match) {
    uint32_t kept = 0;
    view_card_groups_from_missing(groups, match);
    for (uint32_t index = 0; index < groups->count; index++) {
        if (groups->items[index].cents <= 0) continue;
        groups->items[kept] = groups->items[index];
        kept++;
    }
    groups->count = kept;
}

static void fill_check(rows *builder, const void *subject) {
    const view_card_sheet_read *read = subject;
    view_card_sheet_work *work = read->work;
    const cardpay_match *match = &work->match;
    uint32_t extra_groups;
    uint32_t missing_groups;
    put_check_head(builder, read, match);
    if (match->viva_whole == 0 || match->fiscal_whole == 0) return;
    view_card_groups_from_extra(&work->groups, match);
    extra_groups = work->groups.count;
    missing_payments(&work->groups, match);
    missing_groups = work->groups.count;
    put_check_gaps(builder, match, missing_groups, extra_groups);
    view_card_groups_sort(&work->groups);
    put_check_list(builder, match, &work->groups, VIEW_CARD_SHEET_ROW_MISSING);
    view_card_groups_from_extra(&work->groups, match);
    view_card_groups_sort(&work->groups);
    put_check_list(builder, match, &work->groups, VIEW_CARD_SHEET_ROW_EXTRA);
}

bool view_card_check_collect(const view_card_sheet_read *read, unsigned char *place, uint32_t capacity,
                             uint32_t *bytes) {
    rows_reply reply = {.fill = fill_check, .subject = read};
    if (bytes != NULL) *bytes = 0;
    if (!view_card_sheet_reads(read)) return false;
    if (money_bank_night_of(read->bank, read->night) == NULL &&
        money_sales_shared_night_of(read->sales, read->night) == NULL) {
        return true;
    }
    if (!cardpay_match_night(read->bank, read->sales, read->night, &read->work->match)) return false;
    return rows_collect(&reply, place, capacity, bytes);
}
