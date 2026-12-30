#include "systems/posting/editorial/draft_form/src/draft_form_internal.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"

enum { DRAFT_FORM_ORDER = 8, DRAFT_FORM_CENTS_PER_EURO = 100, DRAFT_FORM_CENT_DIGITS = 2 };

static const uint32_t draft_form_short_order[DRAFT_FORM_ORDER] = {
    EDITORIAL_FORM_PART_DATE, EDITORIAL_FORM_PART_TITLE, EDITORIAL_FORM_PART_SHORT, EDITORIAL_FORM_PART_FULL,
    EDITORIAL_FORM_PART_LINEUP, EDITORIAL_FORM_PART_DRESS, EDITORIAL_FORM_PART_PRICES, DRAFT_FORM_PART_LINK
};

static const uint32_t draft_form_long_order[DRAFT_FORM_ORDER] = {
    EDITORIAL_FORM_PART_TITLE, EDITORIAL_FORM_PART_DATE, EDITORIAL_FORM_PART_SHORT, EDITORIAL_FORM_PART_FULL,
    EDITORIAL_FORM_PART_LINEUP, EDITORIAL_FORM_PART_DRESS, EDITORIAL_FORM_PART_PRICES, DRAFT_FORM_PART_LINK
};

static core_str_t draft_form_slice(const draft_text_slice *slice) {
    size_t len = slice->len < slice->cap ? slice->len : slice->cap;
    core_str_t text = {slice->bytes, posting_utf8_prefix(slice->bytes, len, len)};
    return core_str_trim(text);
}

static core_str_t draft_form_content(const draft_text_input *event, uint32_t part, bool bulgarian) {
    if (part == EDITORIAL_FORM_PART_LINEUP) return draft_form_slice(&event->djs);
    if (part == EDITORIAL_FORM_PART_SHORT) {
        return draft_form_slice(bulgarian ? &event->short_description_bg : &event->short_description_en);
    }
    if (part == EDITORIAL_FORM_PART_FULL) return draft_form_slice(bulgarian ? &event->description_bg : &event->description_en);
    if (part == EDITORIAL_FORM_PART_DRESS) return draft_form_slice(bulgarian ? &event->dress_code_bg : &event->dress_code);
    return (core_str_t){NULL, 0};
}

core_str_t draft_form_field(const draft_form_page *page, uint32_t part) {
    const draft_text_input *event = page->request->event;
    if (part == EDITORIAL_FORM_PART_TITLE) return draft_form_slice(&event->name);
    if (part == DRAFT_FORM_PART_LINK) return page->request->link;
    if (event->has_content == 0) return (core_str_t){NULL, 0};
    return draft_form_content(event, part, page->bulgarian);
}

static uint8_t draft_form_ticket_count(const draft_text_input *event) {
    if (event->has_tickets == 0) return 0;
    if (event->ticket_count < DRAFT_TEXT_TICKETS_MAX) return event->ticket_count;
    return DRAFT_TEXT_TICKETS_MAX;
}

static bool draft_form_has_price(const draft_text_input *event) {
    draft_text_ticket ticket;
    for (uint8_t index = 0; index < draft_form_ticket_count(event); index++) {
        event->ticket_of(event->context, index, &ticket);
        if (ticket.price >= 0) return true;
    }
    return false;
}

bool draft_form_has_part(const draft_form_page *page, uint32_t part) {
    if ((page->parts & part) == 0) return false;
    if (part == EDITORIAL_FORM_PART_DATE) return true;
    if (part == EDITORIAL_FORM_PART_PRICES) return draft_form_has_price(page->request->event);
    return draft_form_field(page, part).len > 0;
}

static void draft_form_put_lineup(draft_form_writer *writer, core_str_t names, size_t name_max) {
    core_str_t rest = names;
    bool first = true;
    while (rest.len > 0) {
        core_str_t name;
        core_str_t tail;
        core_str_halve(rest, core_str_from_cstr("\n"), &name, &tail);
        name = core_str_trim((core_str_t){name.ptr, posting_utf8_prefix(name.ptr, name.len, name_max)});
        if (name.len > 0 && !first) draft_form_put_word(writer, ", ");
        first = first && name.len == 0;
        draft_form_put_clean(writer, name, DRAFT_FORM_CLEAN_LINE);
        rest = tail;
    }
}

static void draft_form_put_price(draft_form_writer *writer, const draft_text_ticket *ticket, const draft_form_words *words) {
    uint64_t cents = (uint64_t)ticket->price;
    if (cents == 0) {
        draft_form_put_word(writer, words->free);
        return;
    }
    draft_form_put_number(writer, cents / DRAFT_FORM_CENTS_PER_EURO, 1u);
    draft_form_put_word(writer, ".");
    draft_form_put_number(writer, cents % DRAFT_FORM_CENTS_PER_EURO, DRAFT_FORM_CENT_DIGITS);
    draft_form_put_word(writer, ticket->per_couple != 0 ? words->per_couple : words->per_person);
}

static void draft_form_put_tickets(draft_form_writer *writer, const draft_form_page *page, const draft_form_words *words) {
    const draft_text_input *event = page->request->event;
    const char *between = words->tickets;
    draft_text_ticket ticket;
    for (uint8_t index = 0; index < draft_form_ticket_count(event); index++) {
        core_str_t name;
        event->ticket_of(event->context, index, &ticket);
        if (ticket.price < 0) continue;
        name = draft_form_slice(page->bulgarian ? &ticket.name_bg : &ticket.name_en);
        draft_form_put_word(writer, between);
        draft_form_put_clean(writer, name, DRAFT_FORM_CLEAN_LINE);
        if (name.len > 0) draft_form_put_word(writer, ": ");
        draft_form_put_price(writer, &ticket, words);
        between = "; ";
    }
}

static void draft_form_put_dress(draft_form_writer *writer, core_str_t dress, const draft_form_words *words) {
    if (draft_form_no_dress(dress)) {
        draft_form_put_word(writer, words->no_dress);
        return;
    }
    draft_form_put_word(writer, words->dress);
    draft_form_put_clean(writer, dress, DRAFT_FORM_CLEAN_TEXT);
}

static void draft_form_put_labelled(draft_form_writer *writer, const draft_form_page *page, uint32_t part) {
    const draft_form_words *words = draft_form_words_of(page->bulgarian);
    core_str_t field = draft_form_field(page, part);
    if (part == EDITORIAL_FORM_PART_PRICES) draft_form_put_tickets(writer, page, words);
    if (part == EDITORIAL_FORM_PART_DRESS) draft_form_put_dress(writer, field, words);
    if (part == EDITORIAL_FORM_PART_LINEUP) {
        draft_form_put_word(writer, words->lineup);
        draft_form_put_lineup(writer, field, page->request->event->dj_name_cap);
    }
    if (part == DRAFT_FORM_PART_LINK) {
        draft_form_put_word(writer, words->link);
        draft_form_put(writer, field);
    }
}

static void draft_form_put_part(draft_form_writer *writer, const draft_form_page *page, uint32_t part) {
    if (part == EDITORIAL_FORM_PART_DATE) {
        draft_form_put_date(writer, page);
        return;
    }
    if (part == EDITORIAL_FORM_PART_TITLE) {
        draft_form_put_clean(writer, draft_form_field(page, part), DRAFT_FORM_CLEAN_LINE);
        return;
    }
    if (part == EDITORIAL_FORM_PART_SHORT) {
        draft_form_put_clean(writer, draft_form_field(page, part), DRAFT_FORM_CLEAN_SENTENCES);
        return;
    }
    if (part == EDITORIAL_FORM_PART_FULL) {
        draft_form_put_clean(writer, draft_form_field(page, part), DRAFT_FORM_CLEAN_TEXT);
        return;
    }
    draft_form_put_labelled(writer, page, part);
}

static void draft_form_put_block(draft_form_writer *writer, const draft_form_page *page, const char *opening) {
    const uint32_t heading = (uint32_t)EDITORIAL_FORM_PART_DATE | (uint32_t)EDITORIAL_FORM_PART_TITLE;
    bool long_date = page->request->form->date_style == EDITORIAL_FORM_DATE_LONG;
    const uint32_t *order = long_date ? draft_form_long_order : draft_form_short_order;
    const char *before = opening;
    for (uint32_t index = 0; index < DRAFT_FORM_ORDER; index++) {
        if (!draft_form_has_part(page, order[index])) continue;
        draft_form_put_word(writer, before);
        draft_form_put_part(writer, page, order[index]);
        before = "\n\n";
        if (index == 0 && draft_form_has_part(page, heading & ~order[0])) before = "\n";
    }
}

void draft_form_put_page(draft_form_writer *writer, draft_form_page *page) {
    page->bulgarian = drafting_is_bg(page->request->lang);
    draft_form_put_block(writer, page, "");
    if (!draft_form_two_languages(page->request)) return;
    page->bulgarian = !page->bulgarian;
    draft_form_put_block(writer, page, writer->used > 0 ? "\n\n---\n\n" : "");
    page->bulgarian = !page->bulgarian;
}
