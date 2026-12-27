#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posting_length/posting_length.h"
#include "systems/posting/editorial/week_text/week_text.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    FUZZ_RAW = 512,
    FUZZ_ROOM = 2048,
    FUZZ_WORDS = 512,
    FUZZ_SENTINEL = 0xA5,
    FUZZ_EVENT_SLOTS = 8
};

static char fuzz_raw[FUZZ_RAW];
static char fuzz_room[FUZZ_ROOM + 1];
static char fuzz_words[FUZZ_WORDS];
static week_text_event fuzz_events[FUZZ_EVENT_SLOTS];

static void week_text_fuzz_must(bool holds) {
    if (!holds) {
        __builtin_trap();
    }
}

static size_t week_text_fuzz_take_events(size_t size) {
    size_t offset = 6u;
    size_t count = 0u;
    while (count < FUZZ_EVENT_SLOTS && offset + 8u <= size) {
        unsigned char bytes[8];
        size_t title_len;
        size_t link_len;
        memcpy(bytes, fuzz_raw + offset, sizeof bytes);
        title_len = bytes[5] % 24u;
        link_len = bytes[6] % 16u;
        if (offset + 8u + title_len + link_len > size) {
            break;
        }
        fuzz_events[count] = (week_text_event){
            .start = {.year = 2027, .month = (uint8_t)(1u + bytes[1] % 12u),
                      .day = (uint8_t)(1u + bytes[2] % 28u),
                      .hour = (uint8_t)(bytes[3] % 24u),
                      .minute = (uint8_t)(bytes[4] % 60u)},
            .is_cancelled = (uint8_t)(bytes[7] & 1u),
            .title = {fuzz_raw + offset + 8u, title_len},
            .link = {fuzz_raw + offset + 8u + title_len, link_len}
        };
        fuzz_events[count].event_id[0] = bytes[0];
        offset += 8u + title_len + link_len;
        count += 1u;
    }
    return count;
}

static void week_text_fuzz_check(const week_text_ask *ask, const week_text_out *out) {
    posting_view_buf buf = {.data = fuzz_words, .cap = sizeof fuzz_words};
    uint64_t units = 0u;
    week_text_fuzz_must((unsigned char)fuzz_room[out->cap] == FUZZ_SENTINEL);
    if (out->outcome == WEEK_TEXT_OK) {
        week_text_fuzz_must(posting_length_units(ask->service, (core_str_t){out->text, out->used}, &units));
        week_text_fuzz_must(units == out->units && (out->limit == 0u || out->units <= out->limit));
        return;
    }
    week_text_say_refusal(&buf, out);
    week_text_fuzz_must(!buf.overflow && buf.used > 0u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    week_text_ask ask;
    week_text_out out;
    size_t cap;
    if (size < 6u || size > sizeof fuzz_raw) {
        return 0;
    }
    memcpy(fuzz_raw, data, size);
    memset(fuzz_room, FUZZ_SENTINEL, sizeof fuzz_room);
    cap = ((size_t)data[4] << 3u) % (FUZZ_ROOM + 1u);
    ask = (week_text_ask){
        .first_day = {.year = 2027, .month = 1, .day = 4},
        .events = fuzz_events,
        .event_count = week_text_fuzz_take_events(size),
        .language = data[0] & 1u ? POST_LANG_BG : POST_LANG_EN,
        .service = data[1] & 1u ? 1u : 2u,
        .with_picture = data[2] & 1u,
        .with_links = (data[2] >> 1u) & 1u,
        .text_max_units = data[3],
        .caption_max_units = data[5]
    };
    out = (week_text_out){.text = fuzz_room, .cap = cap};
    (void)week_text_build(&ask, &out);
    week_text_fuzz_check(&ask, &out);
    return 0;
}
