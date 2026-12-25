#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/pageblocks/src/pageblocks_internal.h"

enum { WHOLE_CONTROL_LAST = 0x1F, WHOLE_DELETE = 0x7F, WHOLE_CHANGED_BYTES = 52, WHOLE_CUT_BYTES = 53 };

static const char pageblocks_whole_changed_text[] = "\n(This text holds signs that this page cannot show.)";
static const char pageblocks_whole_cut_text[] = "\n(The text goes on. This page cannot show all of it.)";

_Static_assert(sizeof pageblocks_whole_changed_text - 1 == WHOLE_CHANGED_BYTES, "changed sentence length");
_Static_assert(sizeof pageblocks_whole_cut_text - 1 == WHOLE_CUT_BYTES, "cut sentence length");

typedef struct pageblocks_whole_flags {
    bool cut;
    bool changed;
} pageblocks_whole_flags;

static void pageblocks_whole_put(core_buf_t *out, core_str_t piece, pageblocks_whole_flags *flags) {
    if (flags->cut || core_buf_len(out) + piece.len > PAGEBLOCKS_WHOLE_BYTES) {
        flags->cut = true;
        return;
    }
    core_buf_put_str(out, piece);
}

static bool pageblocks_whole_break(core_buf_t *out, core_str_t text, size_t *place, pageblocks_whole_flags *flags) {
    unsigned char byte = (unsigned char)text.ptr[*place];
    if (byte == '\n') {
        pageblocks_whole_put(out, core_str_from_cstr("\n"), flags);
        return true;
    }
    if (byte != '\r') return false;
    if (*place + 1 < text.len && text.ptr[*place + 1] == '\n') (*place)++;
    pageblocks_whole_put(out, core_str_from_cstr("\n"), flags);
    return true;
}

static bool pageblocks_whole_control(core_buf_t *out, core_str_t text, size_t *place, pageblocks_whole_flags *flags) {
    unsigned char byte = (unsigned char)text.ptr[*place];
    if (pageblocks_whole_break(out, text, place, flags)) return true;
    if (byte == '\t') {
        flags->changed = true;
        pageblocks_whole_put(out, core_str_from_cstr(" "), flags);
        return true;
    }
    if (byte <= WHOLE_CONTROL_LAST || byte == WHOLE_DELETE) {
        flags->changed = true;
        return true;
    }
    return false;
}

static bool pageblocks_whole_step(core_buf_t *out, core_str_t text, size_t *place, pageblocks_whole_flags *flags) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    if (pageblocks_whole_control(out, text, place, flags)) {
        (*place)++;
        return true;
    }
    size_t step = json_utf8_seq_len(bytes + *place, text.len - *place);
    if (step == 0) return false;
    if (json_utf8_hidden(bytes + *place, step) && !json_utf8_in_emoji(bytes, text.len, *place)) {
        flags->changed = true;
    } else {
        pageblocks_whole_put(out, (core_str_t){.ptr = text.ptr + *place, .len = step}, flags);
    }
    *place += step;
    return true;
}

static core_str_t pageblocks_whole_normalize(char *dest, size_t capacity, core_str_t text, pageblocks_whole_flags *flags) {
    core_buf_t out;
    size_t place = 0;
    if (!core_buf_init(&out, dest, capacity)) return (core_str_t){0};
    while (place < text.len) {
        if (!pageblocks_whole_step(&out, text, &place, flags)) return (core_str_t){0};
    }
    return core_buf_str(&out);
}

static size_t pageblocks_whole_fit(core_str_t body, size_t room) {
    size_t used = 0;
    if (body.len <= room) return body.len;
    while (used < room) {
        size_t step = json_utf8_seq_len((const unsigned char *)body.ptr + used, body.len - used);
        if (step == 0 || used + step > room) break;
        used += step;
    }
    return used;
}

static core_str_t pageblocks_whole_sentences(char *dest, size_t capacity, core_str_t body, pageblocks_whole_flags *flags) {
    core_buf_t out;
    size_t room = PAGEBLOCKS_WHOLE_BYTES - (flags->changed ? WHOLE_CHANGED_BYTES : 0);
    if (!core_buf_init(&out, dest, capacity)) return (core_str_t){0};
    if (body.len > room) flags->cut = true;
    if (flags->cut) room -= WHOLE_CUT_BYTES;
    core_buf_put(&out, body.ptr, pageblocks_whole_fit(body, room));
    if (flags->changed) core_buf_put(&out, pageblocks_whole_changed_text, WHOLE_CHANGED_BYTES);
    if (flags->cut) core_buf_put(&out, pageblocks_whole_cut_text, WHOLE_CUT_BYTES);
    return core_buf_str(&out);
}

static core_str_t pageblocks_whole_plain(pageblocks *look, core_str_t clean, pageblocks_whole_flags *flags) {
    const screenframe_letters *letters = look->own.asks.rules->letters;
    core_buf_t out;
    if (letters == NULL) return pageblocks_whole_sentences(look->whole_plain, sizeof look->whole_plain, clean, flags);
    if (!core_buf_init(&out, look->whole_plain, sizeof look->whole_plain)) return (core_str_t){0};
    bool lost = screenframe_plain(letters, clean, &out);
    bool over = core_buf_overflow(&out);
    bool dropped = !over && core_buf_len(&out) < clean.len;
    flags->changed = flags->changed || lost || over || dropped;
    flags->cut = flags->cut || over;
    look->signs_lost = look->signs_lost || lost;
    return pageblocks_whole_sentences(look->whole_clean, sizeof look->whole_clean, core_buf_str(&out), flags);
}

core_str_t pageblocks_whole_clean(pageblocks *look, core_str_t text, pageblocks_slot *slot) {
    pageblocks_whole_flags flags = {0};
    core_str_t clean = pageblocks_whole_normalize(look->whole_clean, sizeof look->whole_clean, text, &flags);
    if (clean.ptr == NULL) {
        slot->words_changed = true;
        return (core_str_t){0};
    }
    core_str_t shown = pageblocks_whole_plain(look, clean, &flags);
    slot->words_cut = slot->words_cut || flags.cut;
    slot->words_changed = slot->words_changed || flags.changed;
    return shown;
}
