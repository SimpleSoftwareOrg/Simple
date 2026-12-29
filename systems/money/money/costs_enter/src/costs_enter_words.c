#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_enter/src/costs_enter_part.h"

static const uint8_t *event_of(const costs_enter_call *call, int32_t night) {
    return call->moved && night == call->moved_from ? call->old->said.event : call->said.event;
}

static void gather(costs_enter_call *call, int32_t night, uint32_t without) {
    const costs_ask_in *input = call->work.input;
    costs_night_pick(input->book, night, &call->room->picked);
    costs_picked *picked = &call->room->picked;
    for (uint32_t index = picked->entry_from[call->line]; without != 0 && index < picked->entry_from[call->line + 1]; index++) {
        if (input->book->entry[picked->entry[index]].said.fact != without) continue;
        for (uint32_t next = index; next + 1 < picked->entry_from[COSTS_LINES_CAP + 1]; next++)
            picked->entry[next] = picked->entry[next + 1];
        for (uint32_t line = call->line + 1; line < COSTS_LINES_CAP + 2; line++) picked->entry_from[line]--;
        return;
    }
}

static costs_source source_among_places(costs_enter_call *call, const costs_place *place) {
    const costs_ask_in *input = call->work.input;
    costs_night_input night_input = {.book = input->book, .venue = input->venue, .sales = input->sales,
                                     .picked = &call->room->picked, .day = place->day};
    costs_night_list list = {.place = call->room->places, .cap = COSTS_ENTER_PLACES};
    size_t count = costs_night_places(&night_input, &call->room->night, call->line, &list);
    for (size_t index = 0; index < count && index < COSTS_ENTER_PLACES; index++) {
        const costs_night_place *found = &call->room->places[index];
        if (found->part == place->part && costs_same_id(found->event, place->event)) return found->source;
    }
    return (costs_source){.from = COSTS_FROM_NOTHING};
}

static costs_source source_at(costs_enter_call *call, int32_t night, uint8_t part, uint32_t without) {
    const costs_ask_in *input = call->work.input;
    costs_place place = {.line = call->line, .day = night, .part = part};
    memcpy(place.event, event_of(call, night), sizeof place.event);
    gather(call, night, without);
    if (call->how == MONEY_COSTS_PER_MONTH) {
        costs_around around = {.picked = &call->room->picked};
        return costs_source_of(input->book, &place, &around);
    }
    return source_among_places(call, &place);
}

static bool gone_on(const costs_enter_call *call) {
    const costs_night_scratch *night = &call->room->night;
    const money_sales_shared_night *sales;
    if (call->how == MONEY_COSTS_PER_MONTH) return false;
    if (call->how == MONEY_COSTS_PER_PERSON_EVENT) {
        for (uint32_t index = 0; index < night->n_events; index++)
            if (costs_same_id(night->events[index].event, call->said.event)) return night->cancelled[index];
        return false;
    }
    if (night->n_live != 0) return false;
    if (night->n_events != 0) return true;
    sales = money_sales_shared_night_of(call->work.input->sales, call->night);
    return sales == NULL || sales->source == MONEY_SOURCE_NONE;
}

static const char *unknown_words(uint8_t why) {
    if (why == COSTS_WHY_NO_RATE) return "not known (no rate)";
    if (why == COSTS_WHY_TWO_RATES) return "not known (two rates)";
    return "not known";
}

static const char *from_words(uint8_t from) {
    static const char *const words[] = {"", " from a bill", " entered by an owner", " from the shift list",
                                        " from the usual crew", " from the rate"};
    return words[from <= COSTS_FROM_RATE ? from : 0];
}

static void put_not_counted(core_buf_t *text, const costs_source *source) {
    if (!source->counted) costs_words_text(text, ", not counted on a night that does not take place");
}

static void put_source(core_buf_t *text, const costs_source *source) {
    if (source->from == COSTS_FROM_NOTHING) {
        costs_words_text(text, "nothing");
        return;
    }
    if (source->from == COSTS_FROM_UNKNOWN) {
        costs_words_text(text, unknown_words(source->why));
        return;
    }
    if (source->estimated) costs_words_text(text, "about ");
    costs_enter_amount(text, source->cents + source->vat_cents);
    costs_words_text(text, " EUR");
    costs_words_text(text, from_words(source->from));
    if (source->from == COSTS_FROM_ENTRY) {
        costs_words_text(text, " (");
        costs_enter_entry_name(text, source->fact);
        costs_words_text(text, ")");
    }
    put_not_counted(text, source);
}

static int64_t counted_cents(const costs_source *source) {
    return source->counted ? source->cents : 0;
}

static const char *span_words(const costs_enter_call *call) {
    return call->how == MONEY_COSTS_PER_MONTH ? "month" : "night";
}

static void put_costs_of(const costs_enter_call *call, const char *rest) {
    costs_words_text(call->work.text, " The costs of the ");
    costs_words_text(call->work.text, span_words(call));
    costs_words_text(call->work.text, rest);
}

static void put_investment(const costs_enter_call *call) {
    costs_words_text(call->work.text, " This is an investment: it does not change what is left of the ");
    costs_words_text(call->work.text, span_words(call));
    costs_words_text(call->work.text, ".");
}

static void put_difference(const costs_enter_call *call, const costs_source *before, const costs_source *after) {
    core_buf_t *text = call->work.text;
    int64_t change = counted_cents(after) - counted_cents(before);
    if (costs_below_result(&call->work.input->book->line[call->line - 1])) {
        put_investment(call);
        return;
    }
    if (after->from == COSTS_FROM_UNKNOWN) {
        put_costs_of(call, " are then not known.");
        return;
    }
    if (before->from == COSTS_FROM_UNKNOWN) {
        put_costs_of(call, " were not known for this line.");
        return;
    }
    put_costs_of(call, " change by ");
    if (change > 0) costs_words_text(text, "+");
    costs_enter_amount(text, change);
    costs_words_text(text, " EUR without VAT.");
}

static void put_night(core_buf_t *text, const costs_enter_call *call, int32_t night) {
    if (call->how != MONEY_COSTS_PER_MONTH) {
        costs_words_day(text, night);
        return;
    }
    costs_words_text(text, "the month from ");
    costs_words_day(text, night);
}

static void put_event(core_buf_t *text, const costs_enter_call *call) {
    const money_venue_event *event = money_venue_event_of(call->work.input->venue, call->said.event);
    if (event == NULL || costs_no_id(call->said.event)) return;
    costs_words_text(text, ", event \"");
    core_buf_put_str(text, costs_words_stored(event->name, MONEY_VENUE_TEXT));
    costs_words_text(text, "\"");
}

static void put_head(costs_enter_call *call) {
    core_buf_t *text = call->work.text;
    costs_words_text(text, call->work.back ? "Take back " : "For ");
    if (call->work.back) {
        costs_enter_entry_name(text, call->old->said.fact);
        costs_words_text(text, " of ");
    }
    costs_words_text(text, "\"");
    core_buf_put_str(text, costs_words_name(call->work.input->book, call->line));
    costs_words_text(text, "\", ");
    put_night(text, call, call->night);
    put_event(text, call);
    if (call->said.part != 0) {
        costs_words_text(text, ", part ");
        costs_words_number(text, call->said.part);
    }
    costs_words_text(text, ".");
}

static void put_new(costs_enter_call *call, const costs_source *after) {
    core_buf_t *text = call->work.text;
    costs_words_text(text, "\nWith this: ");
    if (call->said.state == MONEY_COSTS_ENTRY_ESTIMATED) costs_words_text(text, "about ");
    costs_enter_amount(text, call->said.amount_cents);
    costs_words_text(text, " EUR entered by an owner");
    if (call->said.has_number != 0) {
        costs_words_text(text, ", for ");
        costs_words_quarters(text, call->said.number);
    }
    costs_words_text(text, ", VAT inside ");
    costs_words_percent(text, call->said.vat);
    costs_words_paid(text, call->said.paid);
    put_not_counted(text, after);
    if (call->said.amount_cents == 0) costs_words_text(text, ". 0.00 means it cost nothing");
    costs_words_text(text, ".");
}

static void put_moved(costs_enter_call *call) {
    core_buf_t *text = call->work.text;
    costs_source was = source_at(call, call->moved_from, call->said.part, 0);
    costs_source then = source_at(call, call->moved_from, call->said.part, call->old->said.fact);
    costs_words_text(text, "\n");
    costs_enter_entry_name(text, call->old->said.fact);
    costs_words_text(text, " moves away from ");
    put_night(text, call, call->moved_from);
    costs_words_text(text, "; there it then says: ");
    put_source(text, &then);
    costs_words_text(text, ".");
    put_difference(call, &was, &then);
}

static bool computed(const costs_source *source) {
    return source->from >= COSTS_FROM_SHIFTS;
}

static void put_part_note(costs_enter_call *call) {
    costs_source first;
    if (call->work.back || call->said.part == 0) return;
    first = source_at(call, call->night, 0, 0);
    if (!computed(&first)) return;
    costs_words_text(call->work.text, "\nPart 0 of this line is then not known ");
    costs_words_text(call->work.text, call->how == MONEY_COSTS_PER_MONTH ? "for this month" : "on this night");
    costs_words_text(call->work.text, ". Is that all for this line? Then enter 0 for the others.");
}

static void put_quiet_night(costs_enter_call *call) {
    const money_sales_shared_night *sales;
    if (call->how == MONEY_COSTS_PER_MONTH || call->work.back) return;
    sales = money_sales_shared_night_of(call->work.input->sales, call->night);
    if (call->room->night.n_events != 0 || (sales != NULL && sales->source != MONEY_SOURCE_NONE)) return;
    costs_words_text(call->work.text, "\nThat night has neither an event nor sales; it is entered all the same.");
}

static void put_stands(core_buf_t *text, const char *label, const costs_source *source) {
    costs_words_text(text, label);
    put_source(text, source);
    costs_words_text(text, ".");
}

static costs_source put_after(costs_enter_call *call) {
    costs_source after;
    if (call->work.back) {
        after = source_at(call, call->night, call->said.part, call->old->said.fact);
        put_stands(call->work.text, "\nThen: ", &after);
        return after;
    }
    after = costs_entry_source(&call->said);
    after.counted = call->said.state == MONEY_COSTS_ENTRY_REAL || !gone_on(call);
    put_new(call, &after);
    return after;
}

void costs_enter_describe(costs_enter_call *call) {
    core_buf_t *text = call->work.text;
    costs_source before;
    costs_source after;
    core_buf_truncate(text, 0);
    put_head(call);
    before = source_at(call, call->night, call->said.part, 0);
    put_stands(text, "\nNow: ", &before);
    after = put_after(call);
    put_difference(call, &before, &after);
    put_quiet_night(call);
    if (call->moved) put_moved(call);
    put_part_note(call);
}
