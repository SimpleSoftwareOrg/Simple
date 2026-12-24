#include <string.h>

#include "systems/posting/assist/posting_content_desk/posting_content_desk.h"
#include "systems/posting/editorial/outgoing_fields/outgoing_fields.h"

typedef struct outgoing_words {
    const char *term;
    const char *price;
} outgoing_words;

static const outgoing_words WORDS[OUTGOING_FIELDS_END] = {
    [OUTGOING_TEXT] = {"the post text has a restricted term: edit the text",
                       "the post text has a price, and this channel forbids prices: edit the text"},
    [OUTGOING_EVENT_NAME] = {"the event's name has a restricted term: change it in the calendar",
                             "the event's name has a price, and this channel forbids prices: change it in the calendar"},
    [OUTGOING_PAGE_ADDRESS] = {"the event's page address has a restricted term: change it in the calendar",
                               "the event's page address has a price, and this channel forbids prices: change it in the calendar"},
    [OUTGOING_SHORT_TEXT] = {"the event's short text has a restricted term: change it in the calendar",
                             "the event's short text has a price, and this channel forbids prices: change it in the calendar"},
    [OUTGOING_LINEUP] = {"the event's lineup has a restricted term: change it in the calendar",
                         "the event's lineup has a price, and this channel forbids prices: change it in the calendar"},
    [OUTGOING_DRESS_CODE] = {"the event's dress code has a restricted term: change it in the calendar",
                             "the event's dress code has a price, and this channel forbids prices: change it in the calendar"},
    [OUTGOING_TICKET_NAME] = {"a ticket name has a restricted term: change it in the calendar",
                              "a ticket name has a price, and this channel forbids prices: change it in the calendar"},
    [OUTGOING_TICKET_PRICE] = {"the event has a ticket price, and this channel forbids prices: change the tickets in the calendar",
                               "the event has a ticket price, and this channel forbids prices: change the tickets in the calendar"}};

const char *outgoing_fields_words(const outgoing_refusal *refusal) {
    if (refusal == NULL || refusal->field == OUTGOING_NONE || refusal->field >= OUTGOING_FIELDS_END) return "";
    const outgoing_words *words = &WORDS[refusal->field];
    return refusal->reason == RULES_REFUSE_PRICE ? words->price : words->term;
}

typedef struct outgoing_check {
    const rules_state *rules;
    uint8_t channel;
    outgoing_refusal *out;
} outgoing_check;

static bool judge(const outgoing_check *check, uint8_t field, core_str_t value) {
    if (value.len == 0 || value.ptr == NULL) return false;
    const rules_post_text_req request = {.bytes = (const uint8_t *)value.ptr, .length = value.len, .channel = check->channel};
    rules_text_answer answer;
    rules_check_post_text(check->rules, &request, &answer);
    if (answer.allowed == 1u) return false;
    *check->out = (outgoing_refusal){.field = field, .reason = answer.reason};
    return true;
}

static bool judge_page_address(const outgoing_check *check, const posting_content_event *event) {
    char words[POSTING_BUTTON_SLUG_MAX];
    const size_t length = event->slug_len <= sizeof words ? event->slug_len : sizeof words;
    for (size_t index = 0; index < length; index++) {
        const char letter = event->slug[index];
        words[index] = letter == '-' || letter == '_' ? ' ' : letter;
    }
    return judge(check, OUTGOING_PAGE_ADDRESS, (core_str_t){words, length});
}

static bool judge_event_on_post(const outgoing_check *check, const posting_content_state *content, const outgoing_post *post) {
    const uint32_t slot = posting_event_book_find(content->events, post->event_id);
    if (slot >= POSTING_CONTENT_EVENTS_CAP) return false;
    const posting_content_event *event = &content->events[slot];
    if (event->has_name != 0 && judge(check, OUTGOING_EVENT_NAME, (core_str_t){event->name, event->name_len})) return true;
    return judge_page_address(check, event);
}

static bool judge_ticket(const outgoing_check *check, const posting_event_ticket *ticket, uint8_t use_bg) {
    const core_str_t name = use_bg != 0 ? (core_str_t){ticket->name_bg, ticket->bg_len} : (core_str_t){ticket->name_en, ticket->en_len};
    if (judge(check, OUTGOING_TICKET_NAME, name)) return true;
    if (ticket->price <= 0 || !rules_forbids_prices(check->rules, check->channel)) return false;
    *check->out = (outgoing_refusal){.field = OUTGOING_TICKET_PRICE, .reason = RULES_REFUSE_PRICE};
    return true;
}

static bool judge_desk_plan(const outgoing_check *check, const posting_content_state *content, const outgoing_post *post) {
    posting_content_desk_data plan;
    const uint8_t use_bg = post->lang[0] == 'b' && post->lang[1] == 'g' ? 1u : 0u;
    if (!posting_content_desk_event_facts(content, post->event_id, use_bg, &plan)) return false;
    if (judge(check, OUTGOING_EVENT_NAME, plan.title) || judge(check, OUTGOING_SHORT_TEXT, plan.short_text)) return true;
    if (judge(check, OUTGOING_LINEUP, plan.lineup) || judge(check, OUTGOING_DRESS_CODE, plan.dress_code)) return true;
    for (uint8_t index = 0; index < plan.ticket_count; index++) {
        if (judge_ticket(check, &plan.tickets[index], use_bg)) return true;
    }
    return false;
}

bool outgoing_fields_refused(const outgoing_facts *facts, const outgoing_post *post, outgoing_refusal *out) {
    *out = (outgoing_refusal){0};
    const outgoing_check check = {.rules = facts->rules, .channel = post->channel, .out = out};
    if (judge(&check, OUTGOING_TEXT, post->text)) return true;
    posting_content_channel channel;
    if (!posting_content_channel_of(facts->content, post->channel, &channel)) return false;
    if (channel.mode == EDITORIAL_MODE_DESK) return judge_desk_plan(&check, facts->content, post);
    if (channel.has_desc == 0 || channel.desc.service != POSTING_CONTENT_SERVICE_WITH_EVENT) return false;
    return judge_event_on_post(&check, facts->content, post);
}
