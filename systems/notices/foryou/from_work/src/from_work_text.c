#include "systems/notices/foryou/from_work/src/from_work_internal.h"

#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/mod/notice/catalog/notice_checks.h"

enum { DECIMAL_ROOM = 10, ASCII_CONTROL_LIMIT = 0x20, ASCII_DELETE = 0x7f, ELLIPSIS_BYTES = 3 };

static const char ellipsis_utf8[] = "\xe2\x80\xa6";

void from_work_writer_init(from_work_writer *writer, from_work_out *out) {
    writer->bytes = out->bytes;
    writer->room = out->cap;
    writer->written = sizeof(notice_raise);
    writer->part_limit = 0;
    writer->part_len = 0;
    writer->error = out->cap < sizeof(notice_raise) ? FROM_WORK_NO_ROOM : FROM_WORK_RAISED;
}

void from_work_writer_begin(from_work_writer *writer, uint16_t limit) {
    writer->part_limit = limit;
    writer->part_len = 0;
}

void from_work_writer_bytes(from_work_writer *writer, const char *text, size_t length) {
    if (writer->error != FROM_WORK_RAISED || length == 0) return;
    if (length > (size_t)(writer->part_limit - writer->part_len)) {
        writer->error = FROM_WORK_TEXT_TOO_LONG;
        return;
    }
    if (length > writer->room - writer->written) {
        writer->error = FROM_WORK_NO_ROOM;
        return;
    }
    memcpy(writer->bytes + writer->written, text, length);
    for (size_t index = 0; index < length; index++) {
        writer->written++;
        writer->part_len++;
    }
}

void from_work_writer_text(from_work_writer *writer, const char *text) {
    from_work_writer_bytes(writer, text, strlen(text));
}

void from_work_writer_str(from_work_writer *writer, core_str_t text) {
    from_work_writer_bytes(writer, text.ptr, text.len);
}

void from_work_writer_u32(from_work_writer *writer, uint32_t value) {
    static const char decimal_digits[] = "0123456789";
    char digits[DECIMAL_ROOM];
    size_t count = 0;
    if (value == 0) {
        from_work_writer_bytes(writer, "0", 1);
        return;
    }
    while (value > 0) {
        digits[count] = decimal_digits[value % 10];
        count++;
        value /= 10;
    }
    for (size_t index = count; index > 0; index--) {
        from_work_writer_bytes(writer, &digits[index - 1], 1);
    }
}

static bool shows_as_nothing(const unsigned char *bytes, size_t length, size_t place, size_t span) {
    return json_utf8_hidden(bytes + place, span) && !json_utf8_in_emoji(bytes, length, place);
}

bool from_work_text_ok(core_str_t text, bool required) {
    if (text.len == 0) return !required;
    if (text.ptr == NULL) return false;
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    while (place < text.len) {
        size_t span = json_utf8_seq_len(bytes + place, text.len - place);
        if (span == 0) return false;
        if (span == 1 && (bytes[place] < ASCII_CONTROL_LIMIT || bytes[place] == ASCII_DELETE)) return false;
        if (shows_as_nothing(bytes, text.len, place, span)) return false;
        place += span;
    }
    return true;
}

static size_t cut_utf8_len(core_str_t text, size_t max_bytes) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    size_t kept = 0;
    while (place < text.len) {
        size_t span = json_utf8_seq_len(bytes + place, text.len - place);
        if (span == 0 || span > max_bytes - place) break;
        if (!shows_as_nothing(bytes, place + span, place, span)) kept = place + span;
        place += span;
    }
    return kept;
}

void from_work_put_subject(uint8_t subject[NOTICE_SUBJECT_BYTES], from_work_key key) {
    memset(subject, 0, NOTICE_SUBJECT_BYTES);
    memcpy(subject, &key.seq, sizeof key.seq);
    memcpy(subject + 8, &key.cluster, sizeof key.cluster);
    memcpy(subject + 12, &key.epoch, sizeof key.epoch);
}

void from_work_put_title(from_work_context *context, core_str_t title) {
    from_work_writer_begin(&context->writer, NOTICE_TITLE_MOST);
    if (title.len <= NOTICE_TITLE_MOST) {
        from_work_writer_str(&context->writer, title);
    } else {
        size_t kept = cut_utf8_len(title, NOTICE_TITLE_MOST - ELLIPSIS_BYTES);
        from_work_writer_bytes(&context->writer, title.ptr, kept);
        from_work_writer_bytes(&context->writer, ellipsis_utf8, ELLIPSIS_BYTES);
    }
    context->raise.title_bytes = context->writer.part_len;
}

void from_work_put_remarks(from_work_writer *writer, uint32_t remarks) {
    from_work_writer_u32(writer, remarks);
    from_work_writer_text(writer, remarks == 1 ? " remark answered" : " remarks answered");
}

void from_work_put_duration(from_work_writer *writer, uint32_t seconds) {
    static const uint32_t units[] = {FROM_WORK_DAY_S, FROM_WORK_HOUR_S, FROM_WORK_MINUTE_S, 1};
    static const char *const ones[] = {" day", " hour", " minute", " second"};
    static const char *const manys[] = {" days", " hours", " minutes", " seconds"};
    size_t pick = 3;
    for (size_t index = 0; index < 3; index++) {
        if (seconds % units[index] == 0) {
            pick = index;
            break;
        }
    }
    uint32_t value = seconds / units[pick];
    from_work_writer_text(writer, "Waits ");
    from_work_writer_u32(writer, value);
    from_work_writer_text(writer, value == 1 ? ones[pick] : manys[pick]);
}

from_work_result from_work_finish(from_work_context *context, from_work_out *out) {
    if (context->writer.error != FROM_WORK_RAISED) {
        out->len = 0;
        return context->writer.error;
    }
    if (context->raise.title_bytes == 0 || !notice_raise_holds(&context->raise)) {
        out->len = 0;
        return FROM_WORK_BAD_TEXT;
    }
    memcpy(out->bytes, &context->raise, sizeof context->raise);
    out->len = context->writer.written;
    return FROM_WORK_RAISED;
}
