#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/money/bank/view_card/tests/view_card_model.h"

enum { MODEL_TIMES_MAX = 8, MODEL_SECONDS_DAY = 86400, MODEL_LAST_DAY = 84005, MODEL_OFFSET_S = 7200 };

typedef struct model_group {
    int32_t cents;
    uint32_t count;
    int64_t sum;
    int64_t first_at;
    uint32_t line_bytes;
    uint16_t sample_count;
    uint16_t sample[MODEL_TIMES_MAX];
} model_group;

typedef struct page {
    uint32_t first;
    size_t listed;
    size_t suggestions_bytes;
    size_t limit;
} page;

static model_group model_groups[CARDPAY_NIGHT_SALES_MAX];
static uint32_t model_group_count;

static uint32_t next_unpaired(const cardpay_match *match, uint32_t from) {
    while (from < match->viva_sales && match->viva_pair[from] != 0) from++;
    return from;
}

static uint32_t skip_unpaired(const cardpay_match *match, uint32_t offset) {
    uint32_t position = next_unpaired(match, 0);
    for (uint32_t skipped = 0; skipped < offset && position < match->viva_sales; skipped++) {
        position = next_unpaired(match, position + 1u);
    }
    return position;
}

static void model_clock(int64_t utc) {
    int64_t last = (int64_t)MODEL_LAST_DAY * MODEL_SECONDS_DAY;
    int64_t moment = utc < 0 ? 0 : utc > last ? last : utc;
    int32_t day = eutime_local_day(moment, MODEL_OFFSET_S);
    int64_t second = moment + eutime_offset_s(moment, MODEL_OFFSET_S) - (int64_t)day * MODEL_SECONDS_DAY;
    model_two((uint64_t)(second / 3600));
    view_card_model_put(":");
    model_two((uint64_t)(second % 3600 / 60));
}

static void put_payment(const bank_cardpay_sale *sale) {
    view_card_model_put("- ");
    model_time(sale->ins_utc);
    view_card_model_put(" ");
    view_card_model_eur(sale->amount_cents);
    view_card_model_put(" terminal ");
    model_u64(sale->terminal);
    view_card_model_put(" payment ");
    model_uuid(sale->sale_id);
    view_card_model_put("\n");
}

static void put_suggestion(const cardpay_match *match, const model_group *group) {
    view_card_model_put("- ");
    model_count(group->count, "payment", "payments");
    view_card_model_put(" of ");
    view_card_model_eur(group->cents);
    view_card_model_put(", at ");
    for (uint16_t slot = 0; slot < group->sample_count; slot++) {
        if (slot > 0) view_card_model_put(", ");
        model_clock(match->viva[group->sample[slot]]->ins_utc);
    }
    view_card_model_put(group->count > group->sample_count ? ", ...\n" : ".\n");
}

static void put_receipt(const money_sales_shared_kept *receipt) {
    view_card_model_put("- ");
    model_time(receipt->complete_utc);
    view_card_model_put(" ");
    view_card_model_eur(receipt->card_cents);
    view_card_model_put(" receipt ");
    model_u64(receipt->receipt);
    view_card_model_put("\n");
}

static void put_heading(const cardpay_match *match, bool page_only) {
    view_card_model_put("Suggested lines to ring up on the bar till (a receipt rung up now carries today's date; night ");
    model_date(match->night);
    view_card_model_put(" keeps its own record)");
    if (page_only) view_card_model_put(" (for this page only)");
    if (match->viva_final == 0 || match->fiscal_final == 0) view_card_model_put(" (the night is not final; this may change)");
    view_card_model_put(":\n");
}

static void put_left(const char *label, uint32_t count, int64_t cents) {
    view_card_model_put(label);
    model_u64(count);
    view_card_model_put(", ");
    view_card_model_eur(cents);
    view_card_model_put(".\n");
}

static size_t payment_bytes(const bank_cardpay_sale *sale) {
    size_t mark = model_length();
    size_t bytes;
    put_payment(sale);
    bytes = model_length() - mark;
    model_truncate(mark);
    return bytes;
}

static size_t suggestion_bytes(const cardpay_match *match, const model_group *group) {
    size_t mark = model_length();
    size_t bytes;
    put_suggestion(match, group);
    bytes = model_length() - mark;
    model_truncate(mark);
    return bytes;
}

static size_t left_bytes(const cardpay_match *match) {
    size_t mark = model_length();
    size_t bytes;
    put_left("Receipts paid by card without a Viva payment: ", match->fiscal_left, match->fiscal_left_cents);
    bytes = model_length() - mark;
    model_truncate(mark);
    return bytes;
}

static size_t heading_bytes(const cardpay_match *match, bool page_only) {
    size_t mark = model_length();
    size_t bytes;
    put_heading(match, page_only);
    bytes = model_length() - mark;
    model_truncate(mark);
    return bytes;
}

static model_group *find_group(int32_t cents) {
    for (uint32_t index = 0; index < model_group_count; index++) {
        if (model_groups[index].cents == cents) return &model_groups[index];
    }
    return NULL;
}

static model_group *add_group(int32_t cents, int64_t utc, uint32_t position) {
    model_group *existing = find_group(cents);
    if (existing != NULL) {
        existing->count++;
        existing->sum += cents;
        if (utc < existing->first_at) existing->first_at = utc;
        if (existing->sample_count < MODEL_TIMES_MAX) {
            existing->sample[existing->sample_count] = testfit_u16(position);
            existing->sample_count++;
        }
        return existing;
    }
    model_group *created = &model_groups[model_group_count];
    *created = (model_group){.cents = cents, .count = 1, .sum = cents, .first_at = utc, .sample_count = 1,
                             .sample = {testfit_u16(position)}};
    model_group_count++;
    return created;
}

static uint64_t weight_of(const model_group *group) {
    return group->sum < 0 ? 0u - (uint64_t)group->sum : (uint64_t)group->sum;
}

static bool before(const model_group *left, const model_group *right) {
    if (weight_of(left) != weight_of(right)) return weight_of(left) > weight_of(right);
    if (left->cents != right->cents) return left->cents > right->cents;
    return left->first_at < right->first_at;
}

static void sort_groups(void) {
    for (uint32_t outer = 1; outer < model_group_count; outer++) {
        model_group current = model_groups[outer];
        uint32_t inner = outer;
        while (inner > 0 && before(&current, &model_groups[inner - 1u])) {
            model_groups[inner] = model_groups[inner - 1u];
            inner--;
        }
        model_groups[inner] = current;
    }
}

static void undo_group(model_group *existing, const model_group *saved) {
    if (existing != NULL) {
        *existing = *saved;
        return;
    }
    if (model_group_count > 0) model_group_count--;
}

static bool payment_fits(const page *held, size_t base_used, size_t pay_bytes, size_t next_sugg) {
    return held->listed == 0 || base_used + pay_bytes + next_sugg <= held->limit;
}

static bool try_payment(const cardpay_match *match, uint32_t position, page *held, size_t *base_used) {
    const bank_cardpay_sale *sale = match->viva[position];
    size_t pay_bytes = payment_bytes(sale);
    model_group *existing = find_group(sale->amount_cents);
    model_group saved = existing != NULL ? *existing : (model_group){0};
    model_group *updated = add_group(sale->amount_cents, sale->ins_utc, position);
    uint32_t new_bytes = testfit_u32(suggestion_bytes(match, updated));
    size_t kept = held->suggestions_bytes >= saved.line_bytes ? held->suggestions_bytes - saved.line_bytes : 0;
    size_t next_sugg = kept + new_bytes;
    if (!payment_fits(held, *base_used, pay_bytes, next_sugg)) {
        undo_group(existing, &saved);
        return false;
    }
    updated->line_bytes = new_bytes;
    *base_used += pay_bytes;
    held->suggestions_bytes = next_sugg;
    held->listed++;
    return true;
}

static void plan_page(const cardpay_match *match, page *held) {
    size_t heading = held->first < match->viva_sales ? heading_bytes(match, true) : 0;
    size_t base_used = model_length() + left_bytes(match) + heading;
    model_group_count = 0;
    for (uint32_t position = held->first; position < match->viva_sales; position = next_unpaired(match, position + 1u)) {
        if (!try_payment(match, position, held, &base_used)) break;
    }
}

static void put_payments(const cardpay_match *match, const page *held) {
    uint32_t position = held->first;
    for (size_t written = 0; written < held->listed; written++) {
        put_payment(match->viva[position]);
        position = next_unpaired(match, position + 1u);
    }
}

static void put_suggestions(const cardpay_match *match) {
    sort_groups();
    for (uint32_t index = 0; index < model_group_count; index++) put_suggestion(match, &model_groups[index]);
}

static void put_receipts(const cardpay_match *match, size_t limit) {
    uint32_t shown = 0;
    put_left("Receipts paid by card without a Viva payment: ", match->fiscal_left, match->fiscal_left_cents);
    for (uint32_t position = 0; position < match->fiscal_receipts; position++) {
        size_t mark = model_length();
        if (match->fiscal_pair[position] != 0) continue;
        put_receipt(match->fiscal[position]);
        if (model_length() > limit) {
            model_truncate(mark);
            break;
        }
        shown++;
    }
    if (shown >= match->fiscal_left) return;
    model_count(match->fiscal_left - shown, "more receipt without a Viva payment not shown.",
                "more receipts without a Viva payment not shown.");
    view_card_model_put("\n");
}

void model_unmatched(const cardpay_match *match, uint32_t offset, size_t start) {
    page held = {skip_unpaired(match, offset), 0, 0, model_limit(start)};
    put_left("Viva payments without a receipt: ", match->viva_left, match->viva_left_cents);
    plan_page(match, &held);
    put_payments(match, &held);
    bool page_only = offset > 0 || held.listed < match->viva_left;
    size_t reserved = held.suggestions_bytes + (held.listed > 0 ? heading_bytes(match, page_only) : 0);
    put_receipts(match, held.limit > reserved ? held.limit - reserved : 0);
    if (held.listed > 0) {
        put_heading(match, page_only);
        put_suggestions(match);
    }
    if ((size_t)offset + held.listed < match->viva_left) {
        model_u64(match->viva_left - offset - held.listed);
        view_card_model_put(" more not shown; call again with offset ");
        model_u64((uint64_t)offset + held.listed);
        view_card_model_put(".\n");
    }
}
