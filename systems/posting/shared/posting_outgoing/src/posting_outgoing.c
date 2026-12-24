#include <string.h>

#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"
#include "systems/posting/shared/posting_outgoing/posting_outgoing.h"

_Static_assert(sizeof(posting_desk_json_fields) == 5 * sizeof(core_str_t) + sizeof(void *) + 8 + 2 * sizeof(post_local_date),
               "a new field of the desk plan: decide whether people read it and list it here");

static void list_add(posting_outgoing_list *list, uint8_t field, core_str_t value) {
    if (value.len == 0 || value.ptr == NULL || list->count >= POSTING_OUTGOING_ITEMS) return;
    list->items[list->count] = (posting_outgoing_item){.value = value, .field = field};
    list->count += 1u;
}

static void read_page_address(posting_outgoing_list *list, const posting_content_event *event) {
    const size_t length = event->slug_len <= sizeof list->slug ? event->slug_len : sizeof list->slug;
    for (size_t index = 0; index < length; index++) {
        const char letter = event->slug[index];
        list->slug[index] = letter == '-' || letter == '_' ? ' ' : letter;
    }
    list_add(list, POSTING_OUTGOING_PAGE_ADDRESS, (core_str_t){list->slug, length});
}

static void read_button_event(posting_outgoing_list *list, const posting_content_state *content,
                              const posting_outgoing_post *post) {
    const uint32_t slot = posting_event_book_find(content->events, post->event_id);
    if (slot >= POSTING_CONTENT_EVENTS_CAP) return;
    const posting_content_event *event = &content->events[slot];
    if (event->has_name != 0) list_add(list, POSTING_OUTGOING_EVENT_NAME, (core_str_t){event->name, event->name_len});
    read_page_address(list, event);
}

static void read_ticket(posting_outgoing_list *list, const posting_event_ticket *ticket, uint8_t use_bg) {
    const size_t bg_len = ticket->bg_len <= sizeof ticket->name_bg ? ticket->bg_len : sizeof ticket->name_bg;
    const size_t en_len = ticket->en_len <= sizeof ticket->name_en ? ticket->en_len : sizeof ticket->name_en;
    const core_str_t name = use_bg != 0 ? (core_str_t){ticket->name_bg, bg_len} : (core_str_t){ticket->name_en, en_len};
    list_add(list, POSTING_OUTGOING_TICKET_NAME, name);
    if (ticket->price > 0) list->has_ticket_price = 1u;
}

static void read_desk_plan(posting_outgoing_list *list, const posting_content_state *content,
                           const posting_outgoing_post *post) {
    const uint8_t use_bg = post->lang[0] == 'b' && post->lang[1] == 'g' ? 1u : 0u;
    posting_content_desk_data *plan = &list->plan;
    if (!posting_content_desk_event_facts(content, post->event_id, use_bg, plan)) return;
    list_add(list, POSTING_OUTGOING_EVENT_NAME, plan->title);
    list_add(list, POSTING_OUTGOING_SHORT_TEXT, plan->short_text);
    list_add(list, POSTING_OUTGOING_LINEUP, plan->lineup);
    list_add(list, POSTING_OUTGOING_DRESS_CODE, plan->dress_code);
    for (uint8_t index = 0; index < plan->ticket_count; index++) read_ticket(list, &plan->tickets[index], use_bg);
}

void posting_outgoing_read(const posting_content_state *content, const posting_outgoing_post *post, posting_outgoing_list *list) {
    posting_content_channel channel;
    list->count = 0;
    list->has_ticket_price = 0;
    list_add(list, POSTING_OUTGOING_TEXT, post->text);
    if (!posting_content_channel_of(content, post->channel, &channel)) return;
    if (channel.mode == EDITORIAL_MODE_DESK) read_desk_plan(list, content, post);
    else if (channel.has_desc != 0 && channel.desc.service == POSTING_CONTENT_SERVICE_WITH_EVENT) read_button_event(list, content, post);
}
