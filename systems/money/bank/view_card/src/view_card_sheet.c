#include <stdbool.h>
#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/money/bank/view_card/src/view_card_glue.h"
#include "systems/money/bank/view_card/src/view_card_sheet_part.h"

enum { DECIMAL_BASE = 10, SHEET_SECONDS_DAY = 86400, SHEET_LAST_DAY = 84005 };

int64_t view_card_sheet_clamped_moment(int64_t utc) {
    int64_t limit = (int64_t)SHEET_LAST_DAY * SHEET_SECONDS_DAY - 1;
    int64_t moment = bank_lines_clamped_moment(utc);
    return moment > limit ? limit : moment;
}

size_t view_card_sheet_cents_id(int32_t cents, char out[VIEW_CARD_GROUP_ID_BYTES]) {
    static const char digits_text[] = "0123456789";
    char reversed[VIEW_CARD_GROUP_ID_BYTES];
    uint64_t value = cents < 0 ? 0u - (uint64_t)(int64_t)cents : (uint64_t)(int64_t)cents;
    size_t digits = 0;
    size_t used = 0;
    do {
        reversed[digits] = digits_text[value % DECIMAL_BASE];
        digits++;
        value /= DECIMAL_BASE;
    } while (value != 0);
    if (cents < 0) {
        out[used] = '-';
        used++;
    }
    for (size_t index = 0; index < digits; index++) out[used + index] = reversed[digits - 1u - index];
    return used + digits;
}

static void put_night_head(rows *builder, const view_card_sheet_read *read, const cardpay_match *match) {
    char date[WORDS_DATE_BYTES];
    bool both_final = match->viva_final != 0 && match->fiscal_final != 0;
    bool both_whole = match->viva_whole != 0 && match->fiscal_whole != 0;
    rows_begin(builder, VIEW_CARD_SHEET_ROW_NIGHT);
    rows_text(builder, VIEW_CARD_SHEET_KEY_ID, (core_str_t){date, words_date_text(read->night, date, sizeof date)});
    rows_signed(builder, VIEW_CARD_SHEET_KEY_DAY, read->night);
    rows_unsigned(builder, VIEW_CARD_SHEET_KEY_FINAL, both_final ? 1u : 0u);
    rows_unsigned(builder, VIEW_CARD_SHEET_KEY_WHOLE, both_whole ? 1u : 0u);
    rows_cents(builder, VIEW_CARD_SHEET_KEY_VIVA_CENTS, match->viva_cents);
    rows_cents(builder, VIEW_CARD_SHEET_KEY_RECEIPTS_CENTS, match->fiscal_card_cents);
}

static void put_night_gaps(rows *builder, const cardpay_match *match, uint32_t missing_groups, uint32_t extra_groups) {
    bool truncated = match->truncated != 0;
    rows_unsigned(builder, VIEW_CARD_SHEET_KEY_MISSING_COUNT, match->viva_left);
    rows_cents(builder, VIEW_CARD_SHEET_KEY_MISSING_CENTS, match->viva_left_cents);
    rows_unsigned(builder, VIEW_CARD_SHEET_KEY_MISSING_CUT, truncated || missing_groups > VIEW_CARD_SHEET_GROUPS_MAX ? 1u : 0u);
    rows_unsigned(builder, VIEW_CARD_SHEET_KEY_EXTRA_COUNT, match->fiscal_left);
    rows_cents(builder, VIEW_CARD_SHEET_KEY_EXTRA_CENTS, match->fiscal_left_cents);
    rows_unsigned(builder, VIEW_CARD_SHEET_KEY_EXTRA_CUT, truncated || extra_groups > VIEW_CARD_SHEET_GROUPS_MAX ? 1u : 0u);
    rows_unsigned(builder, VIEW_CARD_SHEET_KEY_TRUNCATED, truncated ? 1u : 0u);
}

static void put_group_row(rows *builder, const view_card_group *group, uint16_t shape) {
    char identity[VIEW_CARD_GROUP_ID_BYTES];
    size_t identity_bytes = view_card_sheet_cents_id(group->cents, identity);
    rows_begin(builder, shape);
    rows_text(builder, VIEW_CARD_SHEET_KEY_GROUP_ID, (core_str_t){identity, identity_bytes});
    rows_cents(builder, VIEW_CARD_SHEET_KEY_GROUP_CENTS, group->cents);
    rows_unsigned(builder, VIEW_CARD_SHEET_KEY_GROUP_COUNT, group->times_count);
    rows_signed(builder, VIEW_CARD_SHEET_KEY_GROUP_FIRST, view_card_sheet_clamped_moment(group->first_at));
    rows_signed(builder, VIEW_CARD_SHEET_KEY_GROUP_LAST, view_card_sheet_clamped_moment(group->last_at));
}

static void put_group_list(rows *builder, const view_card_groups *groups, uint16_t shape) {
    uint32_t shown = groups->count > VIEW_CARD_SHEET_GROUPS_MAX ? (uint32_t)VIEW_CARD_SHEET_GROUPS_MAX : groups->count;
    for (uint32_t index = 0; index < shown; index++) put_group_row(builder, &groups->items[index], shape);
    if (groups->count > shown) rows_rest(builder, shape, groups->count - shown);
}

static void fill_sheet(rows *builder, const void *subject) {
    const view_card_sheet_read *read = subject;
    view_card_sheet_work *work = read->work;
    const cardpay_match *match = &work->match;
    uint32_t extra_groups;
    uint32_t missing_groups;
    put_night_head(builder, read, match);
    if (match->viva_whole == 0 || match->fiscal_whole == 0) return;
    view_card_groups_from_extra(&work->groups, match);
    extra_groups = work->groups.count;
    view_card_groups_from_missing(&work->groups, match);
    missing_groups = work->groups.count;
    put_night_gaps(builder, match, missing_groups, extra_groups);
    view_card_groups_sort(&work->groups);
    put_group_list(builder, &work->groups, VIEW_CARD_SHEET_ROW_MISSING);
    view_card_groups_from_extra(&work->groups, match);
    view_card_groups_sort(&work->groups);
    put_group_list(builder, &work->groups, VIEW_CARD_SHEET_ROW_EXTRA);
}

bool view_card_sheet_reads(const view_card_sheet_read *read) {
    return read != NULL && read->bank != NULL && read->sales != NULL && read->work != NULL &&
           read->night >= VIEW_CARD_SHEET_NIGHT_MIN && read->night <= VIEW_CARD_SHEET_NIGHT_MAX;
}

bool view_card_sheet_night_collect(const view_card_sheet_read *read, unsigned char *place, uint32_t capacity,
                                   uint32_t *bytes) {
    rows_reply reply = {.fill = fill_sheet, .subject = read};
    if (bytes != NULL) *bytes = 0;
    if (!view_card_sheet_reads(read)) return false;
    if (!cardpay_match_night(read->bank, read->sales, read->night, &read->work->match)) return false;
    return rows_collect(&reply, place, capacity, bytes);
}
