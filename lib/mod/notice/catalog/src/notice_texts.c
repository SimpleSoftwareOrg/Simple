#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/notice/catalog/notice_book.h"
#include "lib/mod/notice/catalog/notice_checks.h"

static bool lengths_fit(const notice_raise *raise, uint32_t bytes) {
    if (raise->title_bytes == 0 || raise->choices_bytes > NOTICE_CHOICES_BYTES_MOST) return false;
    if (!notice_text_fits(raise->text_seal, raise->title_bytes, NOTICE_TITLE_MOST)) return false;
    if (!notice_text_fits(raise->words_seal, raise->words_bytes, NOTICE_WORDS_MOST)) return false;
    return (uint32_t)raise->title_bytes + raise->words_bytes + raise->choices_bytes == bytes;
}

static ev_bytes cut(ev_bytes *rest, uint32_t bytes) {
    ev_bytes part = {.bytes = rest->bytes, .len = bytes};
    rest->bytes += bytes;
    rest->len -= bytes;
    return part;
}

static bool cut_choice(ev_bytes *rest, ev_bytes *choice) {
    uint32_t bytes = 0;
    while (bytes < rest->len && rest->bytes[bytes] != '\n') {
        bytes++;
    }
    if (bytes == rest->len || bytes == 0 || bytes > NOTICE_CHOICE_MOST) return false;
    *choice = cut(rest, bytes);
    cut(rest, 1);
    return true;
}

static bool cut_choices(ev_bytes rest, uint8_t count, notice_texts *texts) {
    if (count > NOTICE_CHOICES_MOST) return false;
    for (uint8_t index = 0; index < count; index++) {
        if (!cut_choice(&rest, &texts->choices[index])) return false;
    }
    return rest.len == 0;
}

bool notice_texts_read(const notice_raise *raise, ev_bytes tail, notice_texts *texts) {
    memset(texts, 0, sizeof *texts);
    if (!lengths_fit(raise, tail.len)) return false;
    texts->title = cut(&tail, raise->title_bytes);
    texts->words = cut(&tail, raise->words_bytes);
    if (cut_choices(tail, raise->choices, texts)) return true;
    memset(texts, 0, sizeof *texts);
    return false;
}
