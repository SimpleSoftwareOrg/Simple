#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/mockuppage/src/mockuppage_internal.h"

static const mockuppage_width words_widths[MOCKUPPAGE_WIDTHS] = {
    {.words = "As wide as the window"}, {.words = "Phone 390", .pixels = 390}, {.words = "Tablet 820", .pixels = 820}, {.words = "Desk 1,440", .pixels = 1440}};

core_str_t mockuppage_str(const char *text) {
    return core_str_from_cstr(text);
}

bool mockuppage_is(core_str_t text, const char *other) {
    return core_str_eq(text, mockuppage_str(other));
}

const mockuppage_width *mockuppage_width_at(size_t index) {
    return index < MOCKUPPAGE_WIDTHS ? &words_widths[index] : NULL;
}

static size_t words_step(core_str_t text, size_t place, bool *shown) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t size = json_utf8_seq_len(bytes + place, text.len - place);
    if (size == 1) *shown = !core_ascii_control(bytes[place]);
    else *shown = size > 1 && (!json_utf8_hidden(bytes + place, size) || json_utf8_in_emoji(bytes, text.len, place));
    return size == 0 ? 1 : size;
}

void mockuppage_clean(core_buf_t *words, core_str_t text, size_t most) {
    size_t place = 0;
    while (place < text.len) {
        bool shown = false;
        size_t size = words_step(text, place, &shown);
        if (place + size > most) break;
        if (shown) core_buf_put(words, text.ptr + place, size);
        else core_buf_put_char(words, ' ');
        place += size;
    }
    if (place < text.len) core_buf_put_str(words, mockuppage_str("..."));
}

char mockuppage_letter(uint32_t variant) {
    static const char letters[MOCKUP_VARIANTS_MAX] = {'A', 'B', 'C'};
    if (variant >= 1 && variant <= MOCKUP_VARIANTS_MAX) return letters[variant - 1];
    return '?';
}

void mockuppage_put_spot(const mockuppage_pen *pen, const mockuppage_spot *spot, core_buf_t *words) {
    const mockup_set *set = pen->page->eyes.set;
    core_buf_put_str(words, mockuppage_str("Proposal "));
    core_buf_put_char(words, mockuppage_letter(spot->variant));
    core_buf_put_str(words, mockuppage_str(", "));
    core_buf_put_str(words, mockuppage_str(spot->screen < set->screen_count ? set->screens[spot->screen] : "a page that is gone"));
    core_buf_put_str(words, mockuppage_str(", "));
    if (spot->part[0] == '\0') core_buf_put_str(words, mockuppage_str("no part"));
    else mockuppage_clean(words, mockuppage_str(spot->part), MOCKUP_NAME_MAX);
}
