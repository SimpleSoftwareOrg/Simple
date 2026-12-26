#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/mod/notice/catalog/notice_book.h"
#include "lib/mod/notice/catalog/notice_checks.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/notices/foryou/from_work/from_work.h"

enum { HEAD_BYTES = 32 };

static uint8_t out_bytes[FROM_WORK_RAISE_MAX];
static uint8_t head_bytes[HEAD_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static core_str_t slice_of(const uint8_t *data, size_t size, size_t offset, size_t length) {
    if (offset >= size) return (core_str_t){NULL, 0};
    size_t most = size - offset;
    return (core_str_t){(const char *)(data + offset), length < most ? length : most};
}

static void check_title_shows(ev_bytes title) {
    size_t place = 0;
    while (place < title.len) {
        size_t span = json_utf8_seq_len(title.bytes + place, title.len - place);
        require(span > 0);
        require(!json_utf8_hidden(title.bytes + place, span) || json_utf8_in_emoji(title.bytes, title.len, place));
        place += span;
    }
}

static void check_raised(const from_work_fact *fact, from_work_result result, const from_work_out *out) {
    if (result != FROM_WORK_RAISED) {
        require(out->len == 0);
        return;
    }
    require(out->len >= sizeof(notice_raise) && out->len <= out->cap);
    require(evcat_layout(&notice_raise_entry, out_bytes, out->len) == EVCAT_VALID);
    require(evcat_values(&notice_raise_entry, out_bytes, out->len) == EVCAT_VALID);
    notice_raise raise;
    memcpy(&raise, out_bytes, sizeof raise);
    require(notice_raise_holds(&raise));
    require(raise.title_bytes <= NOTICE_TITLE_MOST);
    require(raise.words_bytes <= NOTICE_WORDS_MOST);
    require(raise.person == fact->person);
    require(raise.choices == 0 && raise.choices_bytes == 0 && raise.can_undo == 0);
    if (fact->kind != FROM_WORK_FACT_FAILED_HANDLED) require(raise.person != 0);
    notice_texts texts;
    ev_bytes tail = {.bytes = out_bytes + sizeof(notice_raise), .len = out->len - sizeof(notice_raise)};
    require(notice_texts_read(&raise, tail, &texts));
    check_title_shows(texts.title);
}

static void check_over(void) {
    from_work_over_fact over = {
        .kind = (from_work_fact_kind)(head_bytes[20] % 11),
        .key = {.seq = head_bytes[21], .cluster = head_bytes[22], .epoch = head_bytes[23]},
        .source = head_bytes[24],
        .person = head_bytes[25],
        .source_system = head_bytes[26],
        .how = head_bytes[27],
    };
    size_t cap = head_bytes[28];
    from_work_out out = {.bytes = out_bytes, .cap = cap < sizeof out_bytes ? cap : sizeof out_bytes, .len = 999};
    from_work_result result = from_work_over(&over, &out);
    if (result != FROM_WORK_OVER) {
        require(out.len == 0);
        return;
    }
    require(out.len == sizeof(notice_over));
    require(evcat_layout(&notice_over_entry, out_bytes, out.len) == EVCAT_VALID);
    require(evcat_values(&notice_over_entry, out_bytes, out.len) == EVCAT_VALID);
}

static void fill_fact(from_work_fact *fact, core_str_t first, core_str_t second) {
    memset(fact, 0, sizeof *fact);
    fact->kind = (from_work_fact_kind)(head_bytes[0] % 11);
    fact->item = (from_work_key){.seq = head_bytes[1], .cluster = head_bytes[2], .epoch = head_bytes[3]};
    fact->ask = (from_work_key){.seq = head_bytes[4], .cluster = head_bytes[5], .epoch = head_bytes[6]};
    fact->source = head_bytes[7];
    fact->person = head_bytes[8];
    fact->round = head_bytes[9] % 6;
    fact->remarks_answered = head_bytes[10] % 5;
    fact->count = head_bytes[11] % 5;
    fact->until_s = head_bytes[12];
    fact->wait_seconds = (uint32_t)head_bytes[13] * 600U;
    fact->place_state = (from_work_place_state)(head_bytes[14] % 4);
    fact->wait_mode = (from_work_wait_mode)(head_bytes[15] % 4);
    fact->handling = (from_work_handling)(head_bytes[16] % 5);
    fact->source_system = head_bytes[17];
    fact->holds_up_known = (head_bytes[18] & 1) != 0;
    fact->holds_up = (head_bytes[18] & 2) != 0 ? head_bytes[19] : 0;
    fact->again = (head_bytes[18] & 4) != 0;
    fact->title = first;
    fact->app_name = second;
    fact->copy_reason = second;
    fact->proposed = second;
    fact->silence_means = second;
    fact->old_priority = second;
    fact->new_priority = second;
    fact->reason = second;
    fact->what_failed = second;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(head_bytes, 0, sizeof head_bytes);
    memcpy(head_bytes, data, size < sizeof head_bytes ? size : sizeof head_bytes);
    core_str_t first = slice_of(data, size, HEAD_BYTES, head_bytes[29]);
    core_str_t second = slice_of(data, size, HEAD_BYTES + first.len, head_bytes[30]);
    size_t cap = (size_t)head_bytes[31] * 8;
    static from_work_fact fact;
    fill_fact(&fact, first, second);
    from_work_out out = {.bytes = out_bytes, .cap = cap < sizeof out_bytes ? cap : sizeof out_bytes, .len = 999};
    check_raised(&fact, from_work_raise(&fact, &out), &out);
    check_over();
    return 0;
}
