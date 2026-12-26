#include <stddef.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/mod/notice/catalog/notice_checks.h"
#include "lib/mod/notice/keep/src/notice_keep_inner.h"

const noticerule_row *notice_keep_rule(const notice_keep_table *table, uint16_t kind) {
    for (uint32_t index = 0; table->rows != NULL && index < table->count; index++) {
        const noticerule_row *rule = &table->rows[index].rule;
        if (table->rows[index].kind != kind) continue;
        return rule->first >= NOTICERULE_STEP_AGENT && rule->first <= NOTICERULE_STEP_PERSON ? rule : NULL;
    }
    return NULL;
}

static bool is_utf8(ev_bytes text) {
    size_t place = 0;
    while (place < text.len) {
        size_t bytes = json_utf8_seq_len(text.bytes + place, text.len - place);
        if (bytes == 0) return false;
        place += bytes;
    }
    return true;
}

static bool texts_good(const notice_raise *raise, ev_bytes tail) {
    notice_texts texts;
    if (!notice_texts_read(raise, tail, &texts)) return false;
    if (raise->text_seal == 0 && !is_utf8(texts.title)) return false;
    if (raise->words_seal == 0 && !is_utf8(texts.words)) return false;
    for (uint32_t index = 0; index < raise->choices; index++) {
        if (!is_utf8(texts.choices[index])) return false;
    }
    return true;
}

uint8_t notice_keep_fault(const noticerule_row *rule, const notice_raise *raise, ev_bytes tail) {
    noticerule_entry entry = {.until = raise->until_s, .facts = raise->facts, .choices = raise->choices,
                              .proposal = raise->proposal, .can_undo = raise->can_undo != 0};
    if (rule == NULL) return NOTICE_REASON_KIND;
    if (!notice_raise_holds(raise)) return NOTICE_REASON_FIELDS;
    if (!texts_good(raise, tail)) return NOTICE_REASON_TEXT;
    return noticerule_silence(&entry, 0) == NOTICERULE_REFUSED ? NOTICE_REASON_PROPOSAL : 0;
}
