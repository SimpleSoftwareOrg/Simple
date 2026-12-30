#include "systems/notices/foryou/from_releases/src/from_releases_internal.h"

#include <limits.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/mod/notice/catalog/notice_checks.h"

enum { DECIMAL_ROOM = 20 };

static void writer_init(from_releases_writer *writer, from_releases_out *out) {
    writer->bytes = out->bytes;
    writer->room = out->cap;
    writer->written = sizeof(notice_raise);
    writer->part_limit = 0;
    writer->part_len = 0;
    writer->error = out->cap < sizeof(notice_raise) ? FROM_RELEASES_NO_ROOM : FROM_RELEASES_RAISED;
}

void from_releases_writer_begin(from_releases_writer *writer, uint16_t limit) {
    writer->part_limit = limit;
    writer->part_len = 0;
}

void from_releases_writer_bytes(from_releases_writer *writer, const char *text, size_t length) {
    if (writer->error != FROM_RELEASES_RAISED || length == 0) return;
    if (length > writer->part_limit - writer->part_len) {
        writer->error = FROM_RELEASES_TEXT_TOO_LONG;
        return;
    }
    if (length > writer->room - writer->written) {
        writer->error = FROM_RELEASES_NO_ROOM;
        return;
    }
    memcpy(writer->bytes + writer->written, text, length);
    for (size_t index = 0; index < length; index++) {
        writer->written++;
        writer->part_len++;
    }
}

void from_releases_writer_text(from_releases_writer *writer, const char *text) {
    from_releases_writer_bytes(writer, text, strlen(text));
}

void from_releases_writer_str(from_releases_writer *writer, core_str_t text) {
    from_releases_writer_bytes(writer, text.ptr, text.len);
}

void from_releases_writer_u64(from_releases_writer *writer, uint64_t value) {
    static const char decimal_digits[] = "0123456789";
    char digits[DECIMAL_ROOM];
    size_t count = 0;
    if (value == 0) {
        from_releases_writer_bytes(writer, "0", 1);
        return;
    }
    while (value > 0) {
        digits[count] = decimal_digits[value % CORE_DECIMAL_BASE];
        count++;
        value /= CORE_DECIMAL_BASE;
    }
    for (size_t index = count; index > 0; index--) {
        from_releases_writer_bytes(writer, &digits[index - 1], 1);
    }
}

bool from_releases_text_ok(core_str_t text, bool required) {
    if (text.len == 0) return !required;
    if (text.ptr == NULL) return false;
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    while (place < text.len) {
        size_t span = json_utf8_seq_len(bytes + place, text.len - place);
        if (span == 0) return false;
        if (span == 1 && core_ascii_control(bytes[place])) return false;
        if (span > 1 && json_utf8_hidden(bytes + place, span)) return false;
        place += span;
    }
    return true;
}

static bool meta_source_ok(const from_releases_meta *meta) {
    if (meta->source == 0 || meta->source > (uint64_t)INT64_MAX) return false;
    return meta->source_system != 0 && meta->source_system <= NOTICE_SYSTEM_MOST;
}

static bool meta_ok(const from_releases_meta *meta, bool has_end, from_releases_result *error) {
    if (!meta_source_ok(meta)) {
        *error = FROM_RELEASES_BAD_SOURCE;
        return false;
    }
    bool bad_holds = !meta->holds_up_known && meta->holds_up != 0;
    bool bad_no_end = !has_end && (meta->until_known || meta->until_s != 0);
    bool bad_with_end = has_end && (meta->until_known != (meta->until_s != 0));
    if (bad_holds || bad_no_end || bad_with_end) {
        *error = FROM_RELEASES_BAD_FACT;
        return false;
    }
    return true;
}

from_releases_result from_releases_prepare(uint16_t kind_number, const from_releases_meta *meta,
                                           from_releases_out *out, from_releases_context *context) {
    if (meta == NULL || out == NULL || out->bytes == NULL) {
        if (out != NULL) out->len = 0;
        return FROM_RELEASES_BAD_ARG;
    }
    out->len = 0;
    const notice_kind_row *row = notice_kinds_by_number(kind_number);
    if (row == NULL) return FROM_RELEASES_BAD_FACT;
    from_releases_result error = FROM_RELEASES_RAISED;
    if (!meta_ok(meta, row->has_end, &error)) return error;
    context->row = row;
    writer_init(&context->writer, out);
    memset(&context->raise, 0, sizeof context->raise);
    return FROM_RELEASES_RAISED;
}

void from_releases_put_subject(uint8_t subject[NOTICE_SUBJECT_BYTES], uint64_t key, uint32_t first, uint32_t second) {
    memset(subject, 0, NOTICE_SUBJECT_BYTES);
    memcpy(subject, &key, sizeof key);
    memcpy(subject + sizeof key, &first, sizeof first);
    memcpy(subject + sizeof key + sizeof first, &second, sizeof second);
}

static uint8_t open_byte(notice_kinds_open opens) {
    switch (opens) {
    case NOTICE_KINDS_OPEN_ITEM: return NOTICE_KINDS_OPEN_ITEM;
    case NOTICE_KINDS_OPEN_QUESTION: return NOTICE_KINDS_OPEN_QUESTION;
    case NOTICE_KINDS_OPEN_ACT: return NOTICE_KINDS_OPEN_ACT;
    case NOTICE_KINDS_OPEN_MACHINE: return NOTICE_KINDS_OPEN_MACHINE;
    case NOTICE_KINDS_OPEN_ACCOUNT: return NOTICE_KINDS_OPEN_ACCOUNT;
    case NOTICE_KINDS_OPEN_RUN: return NOTICE_KINDS_OPEN_RUN;
    case NOTICE_KINDS_OPEN_APPLICATION: return NOTICE_KINDS_OPEN_APPLICATION;
    default: return NOTICE_KINDS_OPEN_NONE;
    }
}

static void init_raise_end(notice_raise *raise, const from_releases_meta *meta, bool has_end) {
    if (!has_end) return;
    if (meta->until_known) {
        raise->until_s = meta->until_s;
    } else {
        raise->facts |= NOTICE_FACT_UNTIL_NOT_KNOWN;
    }
}

void from_releases_init_raise(notice_raise *raise, const from_releases_meta *meta, const notice_kind_row *row,
                              bool known_holds_up) {
    raise->source = meta->source;
    raise->source_system = meta->source_system;
    raise->person = meta->person;
    raise->place = meta->place;
    raise->project = meta->project;
    raise->kind = row->number;
    raise->opens = open_byte(row->opens);
    raise->state = NOTICE_STATE_NOT_KNOWN;
    if (known_holds_up) {
        raise->holds_up = meta->holds_up;
    } else {
        raise->facts |= NOTICE_FACT_HOLDS_UP_NOT_KNOWN;
    }
    init_raise_end(raise, meta, row->has_end);
}

void from_releases_put_title(from_releases_context *context, core_str_t title) {
    from_releases_writer_begin(&context->writer, NOTICE_TITLE_MOST);
    from_releases_writer_str(&context->writer, title);
    context->raise.title_bytes = context->writer.part_len;
}

void from_releases_put_choices(from_releases_context *context) {
    from_releases_writer_begin(&context->writer, NOTICE_CHOICES_BYTES_MOST);
    context->raise.choices = context->row->answers.count;
    for (uint8_t index = 0; index < context->row->answers.count; index++) {
        from_releases_writer_text(&context->writer, context->row->answers.words[index]);
        from_releases_writer_bytes(&context->writer, "\n", 1);
    }
    context->raise.choices_bytes = context->writer.part_len;
}

void from_releases_put_users(from_releases_writer *writer, from_releases_users users) {
    if (users == FROM_RELEASES_USERS_YES) {
        from_releases_writer_text(writer, "Users hurt: yes.");
    } else if (users == FROM_RELEASES_USERS_NO) {
        from_releases_writer_text(writer, "Users hurt: no.");
    } else {
        from_releases_writer_text(writer, "Users hurt: not known.");
    }
}

from_releases_result from_releases_finish(from_releases_context *context, from_releases_out *out) {
    if (context->writer.error != FROM_RELEASES_RAISED) {
        out->len = 0;
        return context->writer.error;
    }
    if (context->raise.title_bytes == 0 || !notice_raise_holds(&context->raise)) {
        out->len = 0;
        return FROM_RELEASES_BAD_TEXT;
    }
    memcpy(out->bytes, &context->raise, sizeof context->raise);
    out->len = context->writer.written;
    return FROM_RELEASES_RAISED;
}
