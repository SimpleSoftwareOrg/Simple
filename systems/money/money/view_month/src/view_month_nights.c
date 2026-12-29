#include <stdint.h>
#include <string.h>

#include "lib/view/words/words.h"
#include "systems/money/money/view_month/src/view_month_part.h"

enum { VIEW_MONTH_EVENT_CANCELLED = 3, VIEW_MONTH_EVENT_NAMES_SHOWN = 2 };
enum { VIEW_MONTH_UTF8_MASK = 0xC0, VIEW_MONTH_UTF8_NEXT = 0x80 };

typedef struct view_month_folded_nights {
    int64_t income;
    int64_t cost;
    int64_t left;
    uint32_t count;
    uint32_t incomplete;
    uint32_t not_final;
    bool estimated;
    bool with_vat;
    bool overflow;
} view_month_folded_nights;

static bool view_month_event_before(const money_venue_event *candidate, const money_venue_event *held) {
    int order = 0;
    if (candidate->core.start_utc != held->core.start_utc) return candidate->core.start_utc < held->core.start_utc;
    order = memcmp(candidate->core.event_id, held->core.event_id, MONEY_VENUE_ID_BYTES);
    return order < 0;
}

static void view_month_take_event(const money_venue_event *event, const money_venue_event **first,
                                  const money_venue_event **second) {
    if (*first == NULL || view_month_event_before(event, *first)) {
        *second = *first;
        *first = event;
        return;
    }
    if (*second == NULL || view_month_event_before(event, *second)) *second = event;
}

static bool view_month_event_shown(const money_venue_event *event, int32_t day) {
    if (event == NULL || event->core.brand == 0 || event->core.status == VIEW_MONTH_EVENT_CANCELLED) return false;
    return money_venue_event_night(event) == day;
}

static uint32_t view_month_day_events(const view_month_sheet_read *read, int32_t day,
                                      const money_venue_event **first, const money_venue_event **second) {
    uint32_t count = 0;
    size_t index = 0;
    *first = NULL;
    *second = NULL;
    while (index < MONEY_VENUE_EVENTS_CAP) {
        const money_venue_event *event = money_venue_event_at(read->venue, index);
        if (view_month_event_shown(event, day)) {
            count++;
            view_month_take_event(event, first, second);
        }
        index++;
    }
    return count;
}

static size_t view_month_cut_length(const char *name) {
    size_t length = MONEY_VENUE_TEXT;
    while (length > 0 && name[length - 1u] != ' ') length--;
    while (length > 0 && name[length - 1u] == ' ') length--;
    if (length > 0) return length;
    length = MONEY_VENUE_TEXT - 1u;
    while (length > 0 && ((unsigned char)name[length] & VIEW_MONTH_UTF8_MASK) == VIEW_MONTH_UTF8_NEXT) length--;
    return length;
}

static void view_month_say_event_name(view_month_line *line, const money_venue_event *event) {
    size_t length = 0;
    while (length < MONEY_VENUE_TEXT && event->name[length] != '\0') length++;
    if (length == 0) {
        view_month_say(line, "(no name)");
        return;
    }
    if (length < MONEY_VENUE_TEXT) {
        core_buf_put(&line->out, event->name, length);
        return;
    }
    core_buf_put(&line->out, event->name, view_month_cut_length(event->name));
    view_month_say(line, "\xE2\x80\xA6");
}

static void view_month_say_events(view_month_line *line, const money_venue_event *first,
                                  const money_venue_event *second, uint32_t count) {
    if (count >= 1u) view_month_say_event_name(line, first);
    if (count >= VIEW_MONTH_EVENT_NAMES_SHOWN) {
        view_month_say(line, ", ");
        view_month_say_event_name(line, second);
    }
    if (count <= VIEW_MONTH_EVENT_NAMES_SHOWN) return;
    view_month_say(line, " and ");
    view_month_count(line, count - VIEW_MONTH_EVENT_NAMES_SHOWN, "more", "more");
}

static void view_month_put_event(rows *builder, const view_month_sheet_read *read, const costs_month_night *night) {
    const money_venue_event *first = NULL;
    const money_venue_event *second = NULL;
    view_month_line line;
    uint32_t count = 0;
    view_month_open(&line);
    if (night->took_place) {
        count = view_month_day_events(read, night->day, &first, &second);
        view_month_say_events(&line, first, second, count);
        if (count == 0) view_month_say(&line, "no event in the calendar");
    } else {
        view_month_say(&line, "nothing took place that day");
    }
    view_month_put(builder, VIEW_MONTH_KEY_EVENT, &line);
}

static void view_month_say_night_income(view_month_line *line, const costs_month_night *night) {
    if (night->income_state == COSTS_NIGHT_SALES_KNOWN) {
        view_month_money(line, night->net_cents);
        return;
    }
    view_month_money(line, night->gross_cents);
    view_month_say(line, " with VAT");
}

static void view_month_build_night_about(view_month_line *line, const costs_month_night *night) {
    if (night->income_state == COSTS_NIGHT_SALES_ABSENT) {
        view_month_say(line, "no income is known");
        return;
    }
    view_month_say_night_income(line, night);
    if (night->cost_cents != 0) {
        view_month_say(line, " less ");
        view_month_money(line, night->cost_cents);
    }
    if (!night->left_known && night->missing > 0 && night->cost_cents != 0) {
        view_month_say(line, " known so far");
        return;
    }
    if (!night->final) view_month_say(line, " so far");
}

static void view_month_say_without_costs(view_month_line *line, const costs_month_night *night) {
    if (night->income_state == COSTS_NIGHT_SALES_ABSENT) {
        view_month_say(line, "no income is known");
    } else if (night->income_state == COSTS_NIGHT_SALES_KNOWN) {
        view_month_money(line, night->gross_cents);
        view_month_say(line, " with VAT");
        if (!night->final) view_month_say(line, " so far");
    } else {
        view_month_say(line, "the VAT is not entered");
    }
}

static void view_month_put_night_about(rows *builder, const view_month_sheet_read *read, const costs_month_night *night) {
    view_month_line line;
    view_month_open(&line);
    if (read->month->has_lines) view_month_build_night_about(&line, night);
    else view_month_say_without_costs(&line, night);
    if (core_buf_len(&line.out) == 0) return;
    rows_begin(builder, VIEW_MONTH_SHAPE_SAID);
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

static int64_t view_month_night_income(const costs_month_night *night) {
    return night->income_state == COSTS_NIGHT_SALES_KNOWN ? night->net_cents : night->gross_cents;
}

static void view_month_put_night_amount(rows *builder, const view_month_sheet_read *read, const costs_month_night *night) {
    view_month_line line;
    bool unknown = read->month->has_lines ? !night->left_known : night->income_state == COSTS_NIGHT_SALES_ABSENT;
    view_month_open(&line);
    if (!unknown && read->month->has_lines) {
        if (night->estimated) view_month_say(&line, "about ");
        view_month_money(&line, night->left_cents);
    }
    if (!unknown && !read->month->has_lines) view_month_money(&line, view_month_night_income(night));
    view_month_put(builder, VIEW_MONTH_KEY_AMOUNT, &line);
    view_month_put_night_about(builder, read, night);
    if (unknown) view_month_put_row_words(builder, VIEW_MONTH_SHAPE_OPEN, "not known");
}

static void view_month_put_night_id(rows *builder, const costs_month_night *night) {
    static const char thing[] = "money_night:";
    char link[sizeof thing + WORDS_DATE_BYTES];
    size_t length = sizeof thing - 1;
    size_t date = 0;
    memcpy(link, thing, length);
    date = words_date_text(night->day, link + length, WORDS_DATE_BYTES);
    rows_text(builder, VIEW_MONTH_KEY_ID, (core_str_t){link + length, date});
    rows_text(builder, VIEW_MONTH_KEY_TO, (core_str_t){link, length + date});
}

static void view_month_put_night_day(rows *builder, const costs_month_night *night) {
    view_month_line line;
    view_month_open(&line);
    view_month_put_short_day(&line, night->day);
    view_month_put(builder, VIEW_MONTH_KEY_DAY, &line);
}

static void view_month_put_night(rows *builder, const view_month_sheet_read *read, const costs_month_night *night) {
    rows_begin(builder, VIEW_MONTH_SHAPE_NIGHT);
    view_month_put_night_id(builder, night);
    view_month_put_night_day(builder, night);
    view_month_put_event(builder, read, night);
    view_month_put_night_amount(builder, read, night);
}

static void view_month_add_night(view_month_folded_nights *fold, const costs_month_night *night, bool costs) {
    fold->count++;
    int64_t income = night->income_state == COSTS_NIGHT_SALES_ABSENT ? 0 : view_month_night_income(night);
    if (__builtin_add_overflow(fold->income, income, &fold->income)) fold->overflow = true;
    if (__builtin_add_overflow(fold->cost, night->cost_cents, &fold->cost)) fold->overflow = true;
    if (__builtin_add_overflow(fold->left, night->left_cents, &fold->left)) fold->overflow = true;
    fold->estimated = fold->estimated || night->estimated;
    fold->with_vat = fold->with_vat || night->income_state == COSTS_NIGHT_SALES_NO_VAT;
    if (costs ? !night->left_known : night->income_state == COSTS_NIGHT_SALES_ABSENT) fold->incomplete++;
    if (!night->final) fold->not_final++;
}

static void view_month_say_fold_sums(view_month_line *line, const view_month_folded_nights *fold, bool costs) {
    if (fold->overflow) {
        view_month_say(line, "more than can be counted");
        return;
    }
    view_month_money(line, fold->income);
    if (fold->with_vat) view_month_say(line, ", some with VAT");
    if (costs) {
        view_month_say(line, " less ");
        view_month_money(line, fold->cost);
        if (fold->incomplete > 0) view_month_say(line, " known so far");
    }
    if (fold->not_final > 0 && (!costs || fold->incomplete == 0)) view_month_say(line, " so far");
}

static void view_month_put_fold_words(rows *builder, const view_month_folded_nights *fold, bool costs) {
    view_month_line line;
    view_month_open(&line);
    view_month_count(&line, fold->count, "earlier night", "earlier nights");
    view_month_put(builder, VIEW_MONTH_KEY_DAY, &line);
    view_month_open(&line);
    view_month_say_fold_sums(&line, fold, costs);
    view_month_put(builder, VIEW_MONTH_KEY_EVENT, &line);
}

static void view_month_put_fold_amount(rows *builder, const view_month_folded_nights *fold, bool costs) {
    view_month_line line;
    view_month_open(&line);
    if (fold->incomplete == 0 && !fold->overflow) {
        if (costs && fold->estimated) view_month_say(&line, "about ");
        view_month_money(&line, costs ? fold->left : fold->income);
    }
    view_month_put(builder, VIEW_MONTH_KEY_AMOUNT, &line);
    if (fold->incomplete > 0 || fold->overflow) view_month_put_row_words(builder, VIEW_MONTH_SHAPE_OPEN, "not known");
}

static void view_month_put_fold_under(rows *builder, const view_month_folded_nights *fold) {
    view_month_line line;
    if (fold->incomplete > 0) {
        view_month_open(&line);
        view_month_count(&line, fold->incomplete, "of them is not complete", "of them are not complete");
        rows_begin(builder, VIEW_MONTH_SHAPE_UNDER);
        view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
    }
    if (fold->not_final == 0) return;
    view_month_open(&line);
    view_month_say(&line, "receipts of ");
    view_month_count(&line, fold->not_final, "of them can still come in", "of them can still come in");
    rows_begin(builder, VIEW_MONTH_SHAPE_UNDER);
    view_month_put(builder, VIEW_MONTH_KEY_TEXT, &line);
}

static void view_month_put_night_fold(rows *builder, const view_month_sheet_read *read, uint32_t from, uint32_t count) {
    static const char link[] = "page_nights:all";
    view_month_folded_nights fold = {0};
    bool costs = read->month->has_lines;
    for (uint32_t index = from; index < count; index++) view_month_add_night(&fold, &read->month->night[index], costs);
    rows_begin(builder, VIEW_MONTH_SHAPE_NIGHT);
    rows_text(builder, VIEW_MONTH_KEY_ID, core_str_from_cstr("earlier"));
    rows_text(builder, VIEW_MONTH_KEY_TO, core_str_from_cstr(link));
    view_month_put_fold_words(builder, &fold, costs);
    view_month_put_fold_amount(builder, &fold, costs);
    view_month_put_fold_under(builder, &fold);
}

void view_month_fill_nights(rows *builder, const view_month_sheet_read *read) {
    uint32_t count = view_month_nights(read->month);
    uint32_t single = count > VIEW_MONTH_NIGHTS_SINGLE ? VIEW_MONTH_NIGHTS_SINGLE - 1u : count;
    if (count == 0) view_month_put_row_words(builder, VIEW_MONTH_SHAPE_NONE, "No night yet.");
    for (uint32_t index = 0; index < single; index++) view_month_put_night(builder, read, &read->month->night[index]);
    if (single < count) view_month_put_night_fold(builder, read, single, count);
}
