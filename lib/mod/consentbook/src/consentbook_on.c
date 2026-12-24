#include <string.h>

#include "lib/mod/consentbook/src/consentbook_glue.h"

static bool same_switch(const consentbook_switched *left, const consentbook_switched *right) {
    if (left->word != right->word || left->checked_day != right->checked_day) return false;
    return memcmp(left->reference, right->reference, sizeof left->reference) == 0;
}

void consentbook_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const consentbook_settings *settings = consentbook_read_settings(view);
    const consentbook_book *book = consentbook_read_book(view);
    (void)head;
    (void)event;
    if (settings == NULL || book == NULL) return;
    for (uint8_t person_class = CONSENTBOOK_STAFF; person_class <= CONSENTBOOK_GUEST; person_class++) {
        const consentbook_switched given = consentbook_switch_of(settings, person_class);
        if (same_switch(&given, &book->switched[person_class - CONSENTBOOK_STAFF])) continue;
        (void)consentbook_emit_switched(out, &given);
    }
}

void consentbook_on_wanted(const ev_view *view, const ev_head *head, const consentbook_wanted *event, ev_out *out) {
    const consentbook_settings *settings = consentbook_read_settings(view);
    const consentbook_book *book = consentbook_read_book(view);
    consentbook_answered answered = {.person = event->person, .person_class = event->person_class, .sorts = event->sorts,
                                     .answer = event->answer};
    consentbook_refused refused = {0};
    (void)head;
    if (settings == NULL || book == NULL) return;
    refused.why = consentbook_judge(settings, book, event);
    if (refused.why != CONSENTBOOK_TAKEN) {
        (void)consentbook_emit_refused(out, &refused);
        return;
    }
    memcpy(answered.text, event->text, sizeof answered.text);
    (void)consentbook_emit_answered(out, &answered);
}
