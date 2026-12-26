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

static core_str_t pageblocks_whole_compose(const screenframe_letters *letters, char *dest, size_t cap, core_str_t clean) {
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    char one[UTF8_MAX_LENGTH];
    core_buf_t out;
    core_buf_t scratch;
    if (!core_buf_init(&out, dest, cap)) return clean;
    drawnsigns_walk_begin(&walk, clean, letters, NULL);
    while (drawnsigns_walk_next(&walk, &sign)) {
        core_str_t piece = {.ptr = clean.ptr + sign.start, .len = sign.bytes};
        bool try_pair = sign.kind == DRAWNSIGNS_NOT_SHOWN && !sign.hidden && !sign.keycap && !sign.line_break;
        if (try_pair && core_buf_init(&scratch, one, sizeof one) && drawnsigns_compose_sign(letters, piece, &scratch)) {
            piece = core_buf_str(&scratch);
        }
        core_buf_put_str(&out, piece);
    }
    return core_buf_overflow(&out) ? clean : core_buf_str(&out);
}

static core_str_t pageblocks_whole_plain(pageblocks *look, core_str_t clean, pageblocks_whole_flags *flags) {
    const screenframe_letters *letters = look->own.asks.rules->letters;
    core_buf_t out;
    if (letters == NULL) return pageblocks_whole_sentences(look->whole_plain, sizeof look->whole_plain, clean, flags);
    clean = pageblocks_whole_compose(letters, look->whole_plain, sizeof look->whole_plain, clean);
    if (!core_buf_init(&out, look->whole_clean, sizeof look->whole_clean)) return (core_str_t){0};
    bool lost = screenframe_plain(letters, clean, &out);
    bool over = core_buf_overflow(&out);
    bool dropped = !over && core_buf_len(&out) < clean.len;
    flags->changed = flags->changed || lost || over || dropped;
    flags->cut = flags->cut || over;
    look->signs_lost = look->signs_lost || lost;
    return pageblocks_whole_sentences(look->whole_plain, sizeof look->whole_plain, core_buf_str(&out), flags);
}

_Static_assert(DRAWNSIGNS_SENTENCE_MAX + WHOLE_CUT_BYTES < PAGEBLOCKS_WHOLE_BYTES, "drawn sentence leaves room for text");

typedef struct pageblocks_whole_drawn_state {
    core_buf_t *out;
    drawnsigns_report *report;
    core_str_t box;
    pageblocks_whole_flags flags;
    bool lost;
    uint8_t reserved[5];
} pageblocks_whole_drawn_state;

static core_str_t pageblocks_whole_box(const screenframe_letters *letters) {
    char copy[16];
    core_buf_t out;
    core_str_t box = core_str_from_cstr("\u25a1");
    if (letters == NULL || letters->signs == NULL) return box;
    if (!core_buf_init(&out, copy, sizeof copy)) return core_str_from_cstr("?");
    bool lost = screenframe_plain(letters, box, &out);
    if (!lost && !core_buf_overflow(&out) && core_str_eq(core_buf_str(&out), box)) return box;
    return core_str_from_cstr("?");
}

static void pageblocks_whole_drawn_browser(pageblocks *look, core_str_t piece, const drawnsigns_sign *sign,
                                           pageblocks_whole_drawn_state *state) {
    const drawnsigns_bundle *drawn = look->own.asks.rules->drawn;
    if (look->drawn_used < drawn->places) {
        if (state->flags.cut || core_buf_len(state->out) + piece.len > PAGEBLOCKS_WHOLE_BYTES) {
            state->flags.cut = true;
            return;
        }
        look->drawn_used++;
        pageblocks_whole_put(state->out, piece, &state->flags);
        return;
    }
    state->flags.changed = true;
    state->lost = true;
    drawnsigns_report_add(state->report, sign, true);
    pageblocks_whole_put(state->out, state->box, &state->flags);
}

static void pageblocks_whole_drawn_miss(const drawnsigns_sign *sign, pageblocks_whole_drawn_state *state) {
    state->flags.changed = true;
    drawnsigns_report_add(state->report, sign, false);
    if (sign->first == '\t') {
        pageblocks_whole_put(state->out, core_str_from_cstr(" "), &state->flags);
        return;
    }
    if (!sign->hidden) {
        state->lost = true;
        pageblocks_whole_put(state->out, state->box, &state->flags);
    } else if (sign->first <= WHOLE_CONTROL_LAST || sign->first == WHOLE_DELETE) {
        state->lost = true;
    }
}

static bool pageblocks_whole_try_compose(const pageblocks *look, core_str_t piece, const drawnsigns_sign *sign,
                                         pageblocks_whole_drawn_state *state) {
    char composed[UTF8_MAX_LENGTH];
    core_buf_t scratch;
    if (sign->hidden || sign->keycap || !core_buf_init(&scratch, composed, sizeof composed)) return false;
    if (!drawnsigns_compose_sign(look->own.asks.rules->letters, piece, &scratch)) return false;
    pageblocks_whole_put(state->out, core_buf_str(&scratch), &state->flags);
    return true;
}

static void pageblocks_whole_drawn_one(pageblocks *look, core_str_t text, const drawnsigns_sign *sign,
                                       pageblocks_whole_drawn_state *state) {
    core_str_t piece = {.ptr = text.ptr + sign->start, .len = sign->bytes};
    if (sign->line_break) {
        pageblocks_whole_put(state->out, core_str_from_cstr("\n"), &state->flags);
    } else if (sign->kind == DRAWNSIGNS_FONT) {
        pageblocks_whole_put(state->out, piece, &state->flags);
    } else if (sign->kind == DRAWNSIGNS_BROWSER) {
        pageblocks_whole_drawn_browser(look, piece, sign, state);
    } else if (!pageblocks_whole_try_compose(look, piece, sign, state)) {
        pageblocks_whole_drawn_miss(sign, state);
    }
}

static size_t pageblocks_whole_fit_drawn(core_str_t body, size_t room) {
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    size_t used = 0;
    if (body.len <= room) return body.len;
    drawnsigns_walk_begin(&walk, body, NULL, NULL);
    while (used < room && drawnsigns_walk_next(&walk, &sign)) {
        if (!sign.valid || used + sign.bytes > room) break;
        used += sign.bytes;
    }
    return used;
}

static core_str_t pageblocks_whole_drawn_finish(char *dest, size_t capacity, core_str_t body, pageblocks_whole_drawn_state *state) {
    core_buf_t out;
    size_t extra = state->report->total > 0 ? drawnsigns_sentence_len(state->report) : 0;
    size_t room = PAGEBLOCKS_WHOLE_BYTES - extra;
    if (!core_buf_init(&out, dest, capacity)) return (core_str_t){0};
    if (body.len > room) state->flags.cut = true;
    if (state->flags.cut) room -= WHOLE_CUT_BYTES;
    core_buf_put(&out, body.ptr, pageblocks_whole_fit_drawn(body, room));
    if (state->report->total > 0) (void)drawnsigns_sentence_write(state->report, &out);
    if (state->flags.cut) core_buf_put(&out, pageblocks_whole_cut_text, WHOLE_CUT_BYTES);
    return core_buf_str(&out);
}

static bool pageblocks_whole_drawn_loop(pageblocks *look, core_str_t text, pageblocks_whole_drawn_state *state) {
    const pageblocks_rules *rules = look->own.asks.rules;
    drawnsigns_walk walk;
    drawnsigns_sign sign;
    drawnsigns_walk_begin(&walk, text, rules->letters, rules->drawn);
    while (drawnsigns_walk_next(&walk, &sign)) {
        if (!sign.valid) return false;
        pageblocks_whole_drawn_one(look, text, &sign, state);
    }
    return true;
}

static core_str_t pageblocks_whole_with_drawn(pageblocks *look, core_str_t text, pageblocks_slot *slot) {
    core_buf_t out;
    drawnsigns_report report = {0};
    uint32_t saved_used = look->drawn_used;
    if (!core_buf_init(&out, look->whole_plain, sizeof look->whole_plain)) return (core_str_t){0};
    pageblocks_whole_drawn_state state = {.out = &out, .report = &report, .box = pageblocks_whole_box(look->own.asks.rules->letters)};
    if (!pageblocks_whole_drawn_loop(look, text, &state)) {
        look->drawn_used = saved_used;
        slot->words_changed = true;
        return (core_str_t){0};
    }
    core_str_t shown = pageblocks_whole_drawn_finish(look->whole_clean, sizeof look->whole_clean, core_buf_str(&out), &state);
    slot->words_cut = slot->words_cut || state.flags.cut;
    slot->words_changed = slot->words_changed || state.flags.changed;
    look->signs_lost = look->signs_lost || state.lost;
    return shown;
}

core_str_t pageblocks_whole_clean(pageblocks *look, core_str_t text, pageblocks_slot *slot) {
    if (look->own.asks.rules->drawn != NULL) return pageblocks_whole_with_drawn(look, text, slot);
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
