#include "lib/view/screenquestion/src/screenquestion_work.h"

enum {
    TABLE_POST = 1U << SCREENQUESTION_GOES_TO | 1U << SCREENQUESTION_GOES_OUT | 1U << SCREENQUESTION_EVENT | 1U << SCREENQUESTION_DAY |
                 1U << SCREENQUESTION_STARTS | 1U << SCREENQUESTION_PRICES | 1U << SCREENQUESTION_BUTTON | 1U << SCREENQUESTION_TEXT |
                 1U << SCREENQUESTION_PICTURES,
    TABLE_CHANNEL = 1U << SCREENQUESTION_CHANNEL
};

_Static_assert((int)SCREENQUESTION_TEXT == (int)SCREENQUESTION_FACTS_MAX, "every item before the text is a fact");

static const char table_who[] = "You can read it here. ~ can approve it.";
static const char table_nobody[] = "You can read it here, but not approve it.";

static const ask_fact table_facts[SCREENQUESTION_FACTS_MAX] = {
    [SCREENQUESTION_GOES_TO] = {.label = "Goes to"},
    [SCREENQUESTION_GOES_OUT] = {.label = "Goes out"},
    [SCREENQUESTION_EVENT] = {.label = "Event"},
    [SCREENQUESTION_DAY] = {.label = "Day"},
    [SCREENQUESTION_STARTS] = {.label = "Starts"},
    [SCREENQUESTION_PRICES] = {.label = "Prices", .none = "no prices in the calendar"},
    [SCREENQUESTION_BUTTON] = {.label = "Button", .none = "no button"},
    [SCREENQUESTION_CHANNEL] = {.label = "Channel"},
};

static const ask_deed table_deeds[SCREENQUESTION_DEED_COUNT] = {
    [SCREENQUESTION_DEED_UNKNOWN] = {.closed = "This cannot be done here", .does = "This page does not know it."},
    [SCREENQUESTION_DEED_NEW_POST] = {.head = "Approve this post?",
                                      .closed = "This post cannot be approved here",
                                      .yes = "Yes, approve",
                                      .does = "A new post goes out.",
                                      .way = " Approve it in Claude.",
                                      .waits = "This post waits for a yes",
                                      .who = table_who,
                                      .nobody = table_nobody,
                                      .needs = TABLE_POST},
    [SCREENQUESTION_DEED_CHANGE] = {.head = "Approve this change?",
                                    .closed = "This change cannot be approved here",
                                    .yes = "Yes, approve",
                                    .does = "The message that is online gets this text.",
                                    .picture = " Its picture stays as it is.",
                                    .way = " Approve it in Claude.",
                                    .waits = "This change waits for a yes",
                                    .who = table_who,
                                    .nobody = table_nobody,
                                    .needs = TABLE_POST},
    [SCREENQUESTION_DEED_AFTER_OLD] = {.head = "Approve this post?",
                                       .closed = "This post cannot be approved here",
                                       .yes = "Yes, approve",
                                       .does = "It waits until the old message is gone. Then a new post goes out.",
                                       .way = " Approve it in Claude.",
                                       .waits = "This post waits for a yes",
                                       .who = table_who,
                                       .nobody = table_nobody,
                                       .needs = TABLE_POST},
    [SCREENQUESTION_DEED_SWITCH_OFF] = {.head = "Switch this channel off?",
                                        .closed = "This channel cannot be switched off here",
                                        .yes = "Yes, switch off",
                                        .does = "Nothing goes out on this channel until somebody switches it on in Claude.",
                                        .way = " Do it in Claude.",
                                        .waits = "You cannot switch this channel off",
                                        .who = "~ can do it.",
                                        .nobody = "An owner can do it.",
                                        .needs = TABLE_CHANNEL},
};

const ask_deed *ask_deed_of(uint8_t deed) {
    return &table_deeds[deed < SCREENQUESTION_DEED_COUNT ? deed : SCREENQUESTION_DEED_UNKNOWN];
}

const ask_fact *ask_fact_of(uint32_t item) {
    return &table_facts[item];
}

uint32_t screenquestion_needs(uint8_t deed) {
    return ask_deed_of(deed)->needs;
}
