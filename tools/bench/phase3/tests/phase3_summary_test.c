#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "tools/bench/phase3/phase3_record.h"
#include "tools/bench/phase3/phase3_summary.h"
#include "tools/bench/phase3/small_prev_lacks.h"
#include "tools/bench/phase3/small_prev_raw.h"
#include "tools/bench/phase3/small_summary.h"

enum { LINE_BYTES = 256, EVENT_PAYLOAD_AT = 48, KINDS_LACKING_MOST = 7, COPY_BYTES = 2 * PHASE3_RECORD_BYTES };

typedef struct changed {
    uint32_t count;
    char first[LINE_BYTES];
} changed;

typedef struct events {
    size_t last;
    size_t before_last;
} events;

static char copy_room[COPY_BYTES];
static char made_room[PHASE3_SUMMARY_BYTES];
static char other_room[PHASE3_SUMMARY_BYTES];
static changed difference;

static core_str_t committed(void) {
    return (core_str_t){(const char *)phase3_small_summary, phase3_small_summary_len};
}

static core_str_t summed(core_str_t file, char *room) {
    core_buf_t out;
    if (!core_buf_init(&out, room, PHASE3_SUMMARY_BYTES) || !phase3_summary(file, &out)) return (core_str_t){NULL, 0};
    return core_buf_str(&out);
}

static bool next_line(core_str_t text, size_t *at_byte, core_str_t *line) {
    size_t start = *at_byte;
    size_t end = start;
    if (start >= text.len) return false;
    while (end < text.len && text.ptr[end] != '\n') end++;
    *line = (core_str_t){text.ptr + start, end - start};
    *at_byte = end + 1u;
    return true;
}

static bool has_line(core_str_t text, core_str_t wanted) {
    size_t at_byte = 0;
    core_str_t line;
    while (next_line(text, &at_byte, &line)) {
        if (core_str_eq(line, wanted)) return true;
    }
    return false;
}

static const changed *lines_only_in(core_str_t text, core_str_t other) {
    size_t at_byte = 0;
    core_str_t line;
    memset(&difference, 0, sizeof difference);
    while (next_line(text, &at_byte, &line)) {
        if (has_line(other, line)) continue;
        if (difference.count == 0u && line.len < sizeof difference.first) memcpy(difference.first, line.ptr, line.len);
        difference.count++;
    }
    return &difference;
}

static bool record_at(size_t offset, size_t length, rawfile_record *record) {
    if (offset >= length) return false;
    return rawfile_parse((const unsigned char *)copy_room + offset, (uint32_t)(length - offset), offset, record);
}

static size_t copy_of_recording(void) {
    core_str_t file = phase3_record();
    if (file.len == 0u || file.len > sizeof copy_room / 2u) return 0;
    memcpy(copy_room, file.ptr, file.len);
    return file.len;
}

static events last_events(size_t length) {
    events found = {0, 0};
    rawfile_record record;
    for (size_t offset = RAWFILE_HEADER_BYTES; record_at(offset, length, &record); offset += record.size) {
        if (record.type != RAWFILE_EVENT) continue;
        found.before_last = found.last;
        found.last = offset;
    }
    return found;
}

static events last_unlike_neighbours(size_t length) {
    events found = {0, 0};
    rawfile_record record;
    size_t previous = 0;
    uint32_t previous_kind = 0;
    for (size_t offset = RAWFILE_HEADER_BYTES; record_at(offset, length, &record); offset += record.size) {
        uint32_t kind = record.type == RAWFILE_EVENT ? ((uint32_t)record.system << 16) | record.head.kind : 0u;
        if (kind != 0u && previous_kind != 0u && kind != previous_kind) found = (events){offset, previous};
        previous = offset;
        previous_kind = kind;
    }
    return found;
}

static size_t record_holding(size_t length, size_t byte) {
    rawfile_record record;
    for (size_t offset = RAWFILE_HEADER_BYTES; record_at(offset, length, &record); offset += record.size) {
        if (byte < offset + record.size) return offset;
    }
    return 0;
}

static const changed *changes_of(size_t length) {
    core_str_t made = summed((core_str_t){copy_room, length}, made_room);
    return lines_only_in(made, summed(phase3_record(), other_room));
}

static void seal_at(ctest_t *test, size_t offset, size_t length) {
    CHECK(test, rawfile_seal((unsigned char *)copy_room + offset, (uint32_t)(length - offset)));
}

static void t_the_recording_sums_up_as_committed(ctest_t *test) {
    core_str_t made = summed(phase3_record(), made_room);
    CHECK(test, made.len > 0u);
    CHECK_EQ_STR(test, lines_only_in(made, committed())->first, "");
    CHECK_EQ_STR(test, lines_only_in(committed(), made)->first, "");
    CHECK_EQ_U64(test, made.len, committed().len);
}

static void t_a_changed_text_changes_only_its_row(ctest_t *test) {
    static const char words[] = "Lists the ";
    size_t length = copy_of_recording();
    size_t byte = RAWFILE_HEADER_BYTES;
    size_t offset;
    const changed *other;
    while (byte + sizeof words < length && memcmp(copy_room + byte, words, sizeof words - 1u) != 0) byte++;
    offset = record_holding(length, byte);
    CHECK(test, offset > 0u);
    copy_room[byte] = 'l';
    seal_at(test, offset, length);
    other = changes_of(length);
    CHECK_EQ_U64(test, other->count, 1);
    CHECK(test, strncmp(other->first, "row ", 4) == 0);
}

static void t_a_changed_payload_byte_names_its_kind(ctest_t *test) {
    size_t length = copy_of_recording();
    size_t offset = last_events(length).last;
    const changed *other;
    CHECK(test, offset > 0u);
    copy_room[offset + EVENT_PAYLOAD_AT] ^= 1;
    seal_at(test, offset, length);
    other = changes_of(length);
    CHECK_EQ_U64(test, other->count, 1);
    CHECK(test, strncmp(other->first, "kind ", 5) == 0);
}

static void t_one_record_more_names_its_kind(ctest_t *test) {
    size_t length = copy_of_recording();
    size_t offset = last_events(length).last;
    rawfile_record record;
    const changed *other;
    CHECK(test, record_at(offset, length, &record));
    memcpy(copy_room + length, copy_room + offset, record.size);
    other = changes_of(length + record.size);
    CHECK_EQ_U64(test, other->count, 1);
    CHECK(test, strncmp(other->first, "kind ", 5) == 0);
}

static void t_a_reordered_pair_names_a_kind(ctest_t *test) {
    size_t length = copy_of_recording();
    events pair = last_unlike_neighbours(length);
    static char held[65536 + 64];
    static rawfile_record first;
    static rawfile_record second;
    const changed *other;
    CHECK(test, record_at(pair.before_last, length, &first) && record_at(pair.last, length, &second));
    memcpy(held, copy_room + pair.before_last, first.size);
    memmove(copy_room + pair.before_last, copy_room + pair.last, second.size);
    memcpy(copy_room + pair.before_last + second.size, held, first.size);
    other = changes_of(length);
    CHECK(test, other->count >= 1u);
    CHECK(test, strncmp(other->first, "kind ", 5) == 0);
}

static core_str_t kind_of_line(core_str_t line) {
    static const char lead[] = "kind ";
    size_t spaces = 0;
    size_t end = sizeof lead - 1u;
    if (line.len < end || memcmp(line.ptr, lead, end) != 0) return (core_str_t){NULL, 0};
    while (end < line.len && spaces < 2u) spaces += line.ptr[end++] == ' ';
    return (core_str_t){line.ptr + sizeof lead - 1u, end - sizeof lead};
}

static bool has_kind(core_str_t text, core_str_t kind) {
    size_t at_byte = 0;
    core_str_t line;
    while (next_line(text, &at_byte, &line)) {
        if (core_str_eq(kind_of_line(line), kind)) return true;
    }
    return false;
}

static uint32_t listed_count(core_str_t list) {
    size_t at_byte = 0;
    core_str_t line;
    uint32_t count = 0;
    while (next_line(list, &at_byte, &line)) count += line.len > 0u && line.ptr[0] != '#';
    return count;
}

static void t_kinds_the_previous_file_lacks_are_listed(ctest_t *test) {
    core_str_t list = {(const char *)phase3_small_prev_lacks, phase3_small_prev_lacks_len};
    core_str_t now = summed(phase3_record(), made_room);
    core_str_t old = summed((core_str_t){(const char *)phase3_small_prev_raw, phase3_small_prev_raw_len}, other_room);
    size_t at_byte = 0;
    core_str_t line;
    uint32_t lacking = 0;
    CHECK(test, now.len > 0u && old.len > 0u);
    while (next_line(now, &at_byte, &line)) {
        core_str_t kind = kind_of_line(line);
        if (kind.len == 0u || has_kind(old, kind)) continue;
        lacking++;
        CHECK(test, has_line(list, kind));
    }
    CHECK_EQ_U64(test, lacking, listed_count(list));
    CHECK(test, lacking <= KINDS_LACKING_MOST);
}

CTEST_SUITE("phase3_summary", {"the_recording_sums_up_as_committed", t_the_recording_sums_up_as_committed},
            {"a_changed_text_changes_only_its_row", t_a_changed_text_changes_only_its_row},
            {"a_changed_payload_byte_names_its_kind", t_a_changed_payload_byte_names_its_kind},
            {"one_record_more_names_its_kind", t_one_record_more_names_its_kind},
            {"a_reordered_pair_names_a_kind", t_a_reordered_pair_names_a_kind},
            {"kinds_the_previous_file_lacks_are_listed", t_kinds_the_previous_file_lacks_are_listed})
