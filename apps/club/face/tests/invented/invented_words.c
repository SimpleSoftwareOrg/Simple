#include <stdbool.h>
#include <stddef.h>

#include "apps/club/face/tests/invented/invented.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"

static const char SHORT_NAME[] = "Night Example";
static const char LONG_NAME[] = "Измисленоимезадълъгредвтаблицатапроверка";
static const char SHORT_WORD[] = "Example";
static const char LONG_WORD[] = "Непротивоконституционствувателствувайте";
static const char SHORT_SENTENCE[] = "Words of an example.";
static const char LONG_SENTENCE[] = "Това е измислено изречение за проба. ";

static core_str_t pick(invented_words words, const char *brief, const char *lengthy) {
    bool is_long = words == INVENTED_LONG || words == INVENTED_FULL;
    if (words == INVENTED_EMPTY) {
        return core_str_from_cstr("");
    }
    return core_str_from_cstr(is_long ? lengthy : brief);
}

core_str_t invented_name(invented_words words) {
    return pick(words, words == INVENTED_HOSTILE ? "# Cancelled" : SHORT_NAME, LONG_NAME);
}

core_str_t invented_word(invented_words words) {
    return pick(words, words == INVENTED_HOSTILE ? "<script>alert(1)</script><img" : SHORT_WORD, LONG_WORD);
}

static size_t whole_letters(core_str_t text, size_t bytes_max) {
    size_t length = text.len < bytes_max ? text.len : bytes_max;
    while (length > 0 && length < text.len && ((unsigned char)text.ptr[length] & 0xC0U) == 0x80U) {
        length--;
    }
    return length;
}

static core_str_t since(const core_buf_t *room, size_t start) {
    if (core_buf_overflow(room)) {
        return (core_str_t){NULL, 0};
    }
    core_str_t whole = core_buf_str(room);
    return (core_str_t){whole.ptr + start, whole.len - start};
}

static core_str_t fill(core_str_t piece, uint32_t bytes_max, core_buf_t *room) {
    size_t start = core_buf_len(room);
    size_t length = whole_letters(piece, bytes_max);
    while (length > 0 && !core_buf_overflow(room)) {
        core_buf_put_str(room, (core_str_t){piece.ptr, length});
        length = whole_letters(piece, bytes_max - (core_buf_len(room) - start));
    }
    return since(room, start);
}

core_str_t invented_sentence(invented_words words, uint32_t bytes_max, core_buf_t *room) {
    if (words == INVENTED_HOSTILE) {
        return invented_hostile(17, bytes_max, room);
    }
    core_str_t piece = pick(words, SHORT_SENTENCE, LONG_SENTENCE);
    if (words == INVENTED_LONG || words == INVENTED_FULL) {
        return fill(piece, bytes_max, room);
    }
    size_t start = core_buf_len(room);
    core_buf_put_str(room, (core_str_t){piece.ptr, whole_letters(piece, bytes_max)});
    return since(room, start);
}

core_str_t invented_day(int64_t base_night_s, int32_t offset, core_buf_t *room) {
    char text[EUTIME_DAY_TEXT_BYTES + 1];
    if (offset < -INVENTED_DAY_OFFSET_MAX || offset > INVENTED_DAY_OFFSET_MAX) {
        return (core_str_t){NULL, 0};
    }
    int32_t day = words_shown_day(base_night_s, INVENTED_OFFSET_S) + offset;
    size_t length = eutime_day_to_text(day, text, sizeof text);
    size_t start = core_buf_len(room);
    core_buf_put_str(room, (core_str_t){text, length});
    return since(room, start);
}
