#include "lib/mod/notice/catalog/notice_checks.h"

bool notice_text_fits(uint8_t text_seal, uint32_t bytes, uint32_t plain_most) {
    if (text_seal == 0 || bytes == 0) return bytes <= plain_most;
    return bytes > NOTICE_SEAL_BYTES && bytes - NOTICE_SEAL_BYTES <= plain_most;
}

static bool not_known_is_zero(const notice_raise *raise) {
    if ((raise->facts & NOTICE_FACT_UNTIL_NOT_KNOWN) != 0 && raise->until_s != 0) return false;
    return (raise->facts & NOTICE_FACT_HOLDS_UP_NOT_KNOWN) == 0 || raise->holds_up == 0;
}

bool notice_raise_holds(const notice_raise *raise) {
    if (raise->choices == 0 && raise->can_undo != 0) return false;
    if ((raise->text_seal == 0) != (raise->text_person == 0)) return false;
    if (!notice_text_fits(raise->text_seal, raise->title_bytes, NOTICE_TITLE_MOST)) return false;
    return notice_text_fits(raise->text_seal, raise->words_bytes, NOTICE_WORDS_MOST) && not_known_is_zero(raise);
}

static bool note_holds(uint8_t text_seal, uint16_t note_bytes, uint32_t person) {
    if (text_seal != 0 && (person == 0 || note_bytes == 0)) return false;
    return notice_text_fits(text_seal, note_bytes, NOTICE_NOTE_MOST);
}

static bool act_holds(uint64_t act, uint8_t way) {
    return act == 0 || way == NOTICE_WAY_TOUCH;
}

bool notice_answer_holds(const notice_answer *answer) {
    return note_holds(answer->text_seal, answer->note_bytes, answer->person) && act_holds(answer->act, answer->way);
}

bool notice_answered_holds(const notice_answered *answered) {
    return note_holds(answered->text_seal, answered->note_bytes, answered->person) && act_holds(answered->act, answered->way);
}
