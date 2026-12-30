#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/resolve_number/resolve_number.h"

static resolve_words_no why_not(message_number_service service, message_number_why why) {
    static const resolve_words_no WORDS[] = {RESOLVE_WORDS_NO_CLEAR, RESOLVE_WORDS_NO_NUMBER, RESOLVE_WORDS_NO_OTHER_NUMBER,
                                             RESOLVE_WORDS_NO_ELSEWHERE, RESOLVE_WORDS_NO_COMPARE};
    uint32_t place = (uint32_t)why;
    if (why == MESSAGE_NUMBER_BAD && service == MESSAGE_NUMBER_FEED) return RESOLVE_WORDS_NO_FEED_NUMBER;
    if (why == MESSAGE_NUMBER_BAD && service == MESSAGE_NUMBER_BUSINESS) return RESOLVE_WORDS_NO_BUSINESS_NUMBER;
    return place < sizeof WORDS / sizeof WORDS[0] ? WORDS[place] : RESOLVE_WORDS_NO_ARGS;
}

resolve_words_no resolve_number_of_send(const resolve_number_wish *wish, message_number *dest) {
    return why_not(wish->place.service, message_number_read(&wish->place, &wish->given, dest));
}

static resolve_words_no keep_known(message_number_service service, core_str_t known, message_number *dest) {
    return message_number_keep(known, dest) ? RESOLVE_WORDS_NO_CLEAR : why_not(service, MESSAGE_NUMBER_BAD);
}

resolve_words_no resolve_number_of_edit(const resolve_number_wish *wish, core_str_t known, message_number *dest) {
    core_str_t home = message_number_home(known);
    message_number_place place = wish->place;
    message_number_why why;
    memset(dest, 0, sizeof *dest);
    if (known.len == 0) return wish->given.message.len + wish->given.url.len > 0 ? RESOLVE_WORDS_NO_KNOWN : RESOLVE_WORDS_NO_CLEAR;
    if (home.len > 0) place.home = home;
    place.is_unknown = 0;
    why = message_number_read(&place, &wish->given, dest);
    if (why != MESSAGE_NUMBER_OK && why != MESSAGE_NUMBER_ASK) return wish->is_corrected != 0 ? why_not(place.service, why) : RESOLVE_WORDS_NO_KNOWN;
    if (message_number_text(dest).len > 0 && !message_number_same(message_number_text(dest), known, true)) {
        return wish->is_corrected != 0 ? RESOLVE_WORDS_NO_CLEAR : RESOLVE_WORDS_NO_KNOWN;
    }
    return keep_known(place.service, known, dest);
}
