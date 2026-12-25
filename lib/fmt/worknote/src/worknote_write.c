#include "lib/fmt/worknote/worknote.h"

static void put_heading(core_buf_t *into, const char *heading) {
    core_buf_put_str(into, core_str_from_cstr(heading));
    core_buf_put_str(into, core_str_from_cstr("\n "));
}

static bool put_text(core_buf_t *into, const char *heading, core_str_t text, uint32_t most) {
    if (text.len == 0 || text.len > most) return false;
    put_heading(into, heading);
    for (size_t place = 0; place < text.len; place++) {
        core_buf_put_char(into, text.ptr[place]);
        if (text.ptr[place] == '\n') core_buf_put_char(into, ' ');
    }
    core_buf_put_char(into, '\n');
    return true;
}

static bool put_long(core_buf_t *into, const char *heading, const worknote_long *text) {
    return put_text(into, heading, (core_str_t){text->bytes, text->length}, WORKNOTE_LONG);
}

static bool put_short(core_buf_t *into, const char *heading, const worknote_short *text) {
    return put_text(into, heading, (core_str_t){text->bytes, text->length}, WORKNOTE_SHORT);
}

static bool put_claim(core_buf_t *into, const worknote_claim *claim) {
    if (!put_short(into, "Claim", &claim->says) || !put_short(into, "Quote", &claim->quote)) return false;
    if (!put_short(into, "Source", &claim->source)) return false;
    put_heading(into, "Place");
    core_buf_put_u64(into, claim->place);
    core_buf_put_char(into, '\n');
    return true;
}

static bool put_note(core_buf_t *into, const worknote *note) {
    bool good = put_long(into, "What", &note->what) && put_long(into, "Why", &note->why);
    for (uint32_t index = 0; good && index < note->rejected_count; index++) good = put_short(into, "Rejected", &note->rejected[index]);
    for (uint32_t index = 0; good && index < note->claim_count; index++) good = put_claim(into, &note->claims[index]);
    return good;
}

bool worknote_write(const worknote *note, core_buf_t *into) {
    core_buf_t before = *into;
    if (core_buf_overflow(into) || note->rejected_count > WORKNOTE_REJECTED_MOST || note->claim_count > WORKNOTE_CLAIMS_MOST) return false;
    if (put_note(into, note) && !core_buf_overflow(into)) return true;
    core_buf_truncate(into, core_buf_len(&before));
    *into = before;
    return false;
}
