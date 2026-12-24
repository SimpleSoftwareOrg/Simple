#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/factory_work/run/page_rows/page_rows.h"
#include "systems/factory_work/run/report/src/report_done.h"

enum { PRINT_FIRST = 0x20, PRINT_LAST = 0x7e, DONE_LINE_LEAST = 40 };

static const char done_cut[] = " (cut)";
static const char done_withheld[] = "(withheld: looks like a key or a path of this machine)";
static const char done_met[] = ". met";
static const char done_not_met[] = ". not met";
static const char done_unchecked[] = ". not checked";
static const char done_colon[] = ": ";
static const char done_dash[] = " -- ";

unsigned char report_plain(unsigned char letter) {
    if (letter < PRINT_FIRST || letter > PRINT_LAST) return '?';
    return letter == '`' || letter == '~' || letter == '@' || letter == '#' ? '?' : letter;
}

static unsigned char literal(unsigned char letter) {
    if (letter == '\n' || letter == '\r' || letter == '\t') return ' ';
    if (letter == '"') return '\'';
    if (letter == '\\') return '/';
    return report_plain(letter);
}

static bool ends_as_an_address(const char *into, uint32_t used) {
    return used >= 3u && memcmp(into + used - 3u, "://", 3u) == 0;
}

static uint32_t unlinked(char *into, uint32_t used) {
    while (ends_as_an_address(into, used)) {
        into[used - 3u] = '/';
        used--;
    }
    return used;
}

static uint32_t cut_short(char *into, uint32_t cap) {
    uint32_t mark = (sizeof done_cut - 1u) & UINT32_MAX;
    memcpy(into + cap - mark, done_cut, mark);
    return cap;
}

static uint32_t copy_literal(char *into, uint32_t cap, core_str_t text) {
    uint32_t used = 0;
    for (size_t place = 0; place < text.len; place++) {
        if (used == cap) return cut_short(into, cap);
        into[used] = (char)literal((unsigned char)text.ptr[place]);
        used = unlinked(into, used + 1u);
    }
    return used;
}

uint32_t report_words(char *into, uint32_t cap, core_str_t text) {
    uint32_t used = copy_literal(into, cap, text);
    core_str_t written = {into, used};
    if (!page_rows_telling(text) && !page_rows_telling(written)) return used;
    return copy_literal(into, cap, core_str_from_cstr(done_withheld));
}

static const char *answer_word(uint32_t answer) {
    if (answer == REPORT_MET) return done_met;
    return answer == REPORT_NOT_MET ? done_not_met : done_unchecked;
}

static void put_part(core_buf_t *line, const char *lead, const char *words, uint32_t len) {
    if (len == 0u) return;
    core_buf_put_str(line, core_str_from_cstr(lead));
    core_buf_put(line, words, len);
}

static uint32_t line_of(report_reader *reader, uint32_t answer, uint32_t number) {
    core_buf_t line;
    if (!core_buf_init(&line, reader->done_line, sizeof reader->done_line)) return 0;
    core_buf_put_u64(&line, number);
    core_buf_put_str(&line, core_str_from_cstr(answer_word(answer)));
    put_part(&line, done_colon, reader->done_item, reader->item_bytes);
    put_part(&line, done_dash, reader->done_note, reader->note_bytes);
    return core_buf_len(&line) & UINT32_MAX;
}

static void add_line(const report_reader *reader, uint32_t len, report *into) {
    uint32_t room = REPORT_DONE_BYTES - into->done_bytes - 1u;
    memcpy(into->done + into->done_bytes, reader->done_line, len < room ? len : room);
    if (len > room) len = cut_short(into->done + into->done_bytes, room);
    into->done_bytes += len;
    into->done[into->done_bytes] = '\n';
    into->done_bytes++;
    into->done_shown++;
}

void report_done_keep(report_reader *reader, uint32_t answer, report *into) {
    uint32_t number = into->done_all + 1u;
    into->done_all = number;
    into->done_notes += reader->note_bytes != 0u ? 1u : 0u;
    if (number > REPORT_DONE_ITEMS || number != into->done_shown + 1u) return;
    if (REPORT_DONE_BYTES - into->done_bytes <= DONE_LINE_LEAST) return;
    add_line(reader, line_of(reader, answer, number), into);
}
