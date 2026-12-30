#include "lib/mod/notice/catalog/notice_checks.h"

bool notice_text_fits(uint8_t seal, uint32_t bytes, uint32_t plain_most) {
    if (seal == 0) return bytes <= plain_most;
    return bytes > NOTICE_SEAL_ADDS && bytes <= plain_most + NOTICE_SEAL_ROOM;
}

static bool not_known_is_zero(const notice_raise *raise) {
    if ((raise->facts & NOTICE_FACT_UNTIL_NOT_KNOWN) != 0 && raise->until_s != 0) return false;
    return (raise->facts & NOTICE_FACT_HOLDS_UP_NOT_KNOWN) == 0 || raise->holds_up == 0;
}

static bool texts_hold(const notice_raise *raise) {
    bool sealed = raise->text_seal != 0 || raise->words_seal != 0;
    if (sealed != (raise->text_person != 0)) return false;
    return notice_text_fits(raise->text_seal, raise->title_bytes, NOTICE_TITLE_MOST) &&
           notice_text_fits(raise->words_seal, raise->words_bytes, NOTICE_WORDS_MOST);
}

bool notice_raise_holds(const notice_raise *raise) {
    if (raise->choices == 0 && raise->can_undo != 0) return false;
    return texts_hold(raise) && not_known_is_zero(raise);
}

bool notice_way_holds(uint8_t way, uint32_t person, uint64_t act) {
    switch (way) {
    case NOTICE_WAY_OWN: return person != 0 && act == 0;
    case NOTICE_WAY_TOUCH: return person != 0 && act != 0;
    case NOTICE_WAY_LEAD:
    case NOTICE_WAY_SILENCE: return person == 0 && act == 0;
    default: return false;
    }
}

static bool request_way_holds(uint8_t way, uint32_t person, uint64_t act) {
    return way != NOTICE_WAY_SILENCE && notice_way_holds(way, person, act);
}

static bool note_holds(uint8_t text_seal, uint16_t note_bytes, uint32_t person) {
    return (text_seal == 0 || person != 0) && notice_text_fits(text_seal, note_bytes, NOTICE_NOTE_MOST);
}

bool notice_answer_holds(const notice_answer *answer) {
    return request_way_holds(answer->way, answer->person, answer->act) &&
           note_holds(answer->text_seal, answer->note_bytes, answer->person);
}

bool notice_answered_holds(const notice_answered *answered) {
    return notice_way_holds(answered->way, answered->person, answered->act) &&
           note_holds(answered->text_seal, answered->note_bytes, answered->person);
}

bool notice_repaired_holds(const notice_repaired *repaired) {
    return request_way_holds(repaired->way, repaired->person, repaired->act);
}
