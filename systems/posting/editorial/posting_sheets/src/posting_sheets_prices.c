#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

static core_str_t name_of(const posting_page_ticket *ticket) {
    return ticket->name_en.ptr != NULL && ticket->name_en.len > 0u ? ticket->name_en : ticket->name_bg;
}

static void put_price(rows *builder, const posting_page_ticket *ticket, uint32_t place) {
    rows_begin(builder, POSTING_SHEETS_SHAPE_PRICE);
    rows_unsigned(builder, POSTING_PRICE_KEY_ID, place);
    posting_sheets_put_words(builder, POSTING_PRICE_KEY_NAME, name_of(ticket));
    rows_unsigned(builder, POSTING_PRICE_KEY_PLACE_NUMBER, place);
    rows_cents(builder, POSTING_PRICE_KEY_PRICE_CENTS, ticket->price < 0 ? 0 : ticket->price);
    rows_unsigned(builder, POSTING_PRICE_KEY_FOR_TWO, ticket->per_couple != 0u ? 1u : 0u);
}

void posting_sheets_put_prices(rows *builder, const posting_page_show_source *source) {
    const posting_page_show_input *input = source->input;
    const posting_page_show_room *room = source->room;
    const uint32_t count = input->ticket_count <= POSTING_PAGE_TICKETS_MAX ? input->ticket_count : POSTING_PAGE_TICKETS_MAX;
    if (input->has_event == 0u || (input->tickets == NULL && room->get_ticket == NULL)) return;
    for (uint32_t index = 0u; index < count; index++) {
        posting_page_ticket ticket = {0};
        if (room->get_ticket != NULL) room->get_ticket(room->place_ctx, index, &ticket);
        else ticket = input->tickets[index];
        put_price(builder, &ticket, index + 1u);
    }
}
