#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/lake/tickets/src/laketickets_internal.h"

enum {
    FIELD_NONE = 0,
    FIELD_NUMBER = 1,
    FIELD_STATE = 2,
    FIELD_TITLE = 4,
    FIELD_BODY = 8,
    FIELD_AUTHOR = 16,
    FIELD_ALL = 31
};

static jpull_kind_t next_token(laketickets_book *book) {
    while (jpull_next(&book->pull, &book->token) == JP_NEED_MORE) {
        size_t length = book->source.read(book->source.context, book->chunk, sizeof book->chunk);
        bool is_read = length <= sizeof book->chunk;
        if (!is_read) book->code = LAKETICKETS_UNREAD;
        if (is_read && jpull_feed(&book->pull, (core_str_t){book->chunk, length}, length == 0)) continue;
        book->token.kind = JP_ERROR;
        break;
    }
    return book->token.kind;
}

static bool skip_value(laketickets_book *book) {
    uint32_t depth = 0;
    for (;; (void)next_token(book)) {
        jpull_kind_t kind = book->token.kind;
        if (kind == JP_ERROR || kind == JP_END) return false;
        if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) depth++;
        if (kind == JP_END_OBJ || kind == JP_END_ARR) depth--;
        if (depth == 0) return true;
    }
}

static uint32_t field_of(core_str_t key) {
    if (core_str_eq(key, (core_str_t){"number", 6})) return FIELD_NUMBER;
    if (core_str_eq(key, (core_str_t){"state", 5})) return FIELD_STATE;
    if (core_str_eq(key, (core_str_t){"title", 5})) return FIELD_TITLE;
    if (core_str_eq(key, (core_str_t){"body", 4})) return FIELD_BODY;
    if (core_str_eq(key, (core_str_t){"author", 6})) return FIELD_AUTHOR;
    return FIELD_NONE;
}

static bool read_author(laketickets_book *book) {
    if (book->token.kind == JP_NULL) {
        book->seen_fields |= FIELD_AUTHOR;
        return true;
    }
    if (book->token.kind != JP_BEGIN_OBJ) return skip_value(book);
    while (next_token(book) == JP_KEY) {
        bool is_login = !book->token.overlong && core_str_eq(book->token.text, (core_str_t){"login", 5});
        (void)next_token(book);
        if (is_login && book->token.kind == JP_STRING && !book->token.overlong) {
            book->now.is_user = laketickets_is_member(book, book->token.text);
        }
        if (!skip_value(book)) return false;
    }
    if (book->token.kind != JP_END_OBJ) return false;
    book->seen_fields |= FIELD_AUTHOR;
    return true;
}

static void take_number(laketickets_book *book) {
    uint64_t value = 0;
    if (book->token.kind != JP_NUMBER || book->token.overlong) return;
    if (!core_parse_u64(book->token.text, &value) || value < 1 || value > UINT32_MAX) return;
    book->now.number = (uint32_t)value;
    book->seen_fields |= FIELD_NUMBER;
}

static void take_state(laketickets_book *book) {
    if (book->token.kind != JP_STRING || book->token.overlong) return;
    if (core_str_eq(book->token.text, (core_str_t){"OPEN", 4})) {
        book->is_closed = false;
        book->seen_fields |= FIELD_STATE;
    } else if (core_str_eq(book->token.text, (core_str_t){"CLOSED", 6})) {
        book->is_closed = true;
        book->seen_fields |= FIELD_STATE;
    }
}

static void take_title_or_body(laketickets_book *book, uint32_t field) {
    if (field == FIELD_TITLE && book->token.kind == JP_STRING && !book->token.overlong) {
        laketickets_clean_title(&book->now, book->token.text);
        book->seen_fields |= FIELD_TITLE;
    } else if (field == FIELD_BODY && (book->token.kind == JP_STRING || book->token.kind == JP_NULL)) {
        core_str_t body = book->token.kind == JP_NULL ? (core_str_t){"", 0} : book->token.text;
        laketickets_take_body(book, body, book->token.overlong);
        book->seen_fields |= FIELD_BODY;
    }
}

static bool take_field(laketickets_book *book, uint32_t field) {
    if (field == FIELD_AUTHOR) return read_author(book);
    if (field == FIELD_NUMBER) take_number(book);
    if (field == FIELD_STATE) take_state(book);
    if (field == FIELD_TITLE || field == FIELD_BODY) take_title_or_body(book, field);
    return skip_value(book);
}

static bool read_object(laketickets_book *book) {
    while (next_token(book) == JP_KEY) {
        uint32_t field = book->token.overlong ? FIELD_NONE : field_of(book->token.text);
        (void)next_token(book);
        if (field != FIELD_NONE && (book->seen_fields & field) != 0) {
            book->now.look |= LAKETICKETS_UNREADABLE;
            if (!skip_value(book)) return false;
            continue;
        }
        if (!take_field(book, field)) return false;
    }
    return book->token.kind == JP_END_OBJ;
}

static laketickets_code finish_element(laketickets_book *book, uint32_t project) {
    if (book->is_closed && (book->seen_fields & FIELD_NUMBER) != 0 && (book->seen_fields & FIELD_STATE) != 0) {
        book->tie_count = book->now.first_tie;
        if (!laketickets_keep_closed(book, project, book->now.number)) return LAKETICKETS_TOO_MANY;
        book->counts[project].listed++;
        book->counts[project].closed++;
        return LAKETICKETS_DONE;
    }
    if (book->seen_fields != FIELD_ALL) book->now.look |= LAKETICKETS_UNREADABLE;
    book->now.tie_count = book->tie_count - book->now.first_tie;
    if (!laketickets_keep_row(book, &book->now)) return LAKETICKETS_TOO_MANY;
    book->counts[project].listed++;
    book->counts[project].rows++;
    return LAKETICKETS_DONE;
}

static laketickets_code read_element(laketickets_book *book, uint32_t project) {
    memset(&book->now, 0, sizeof book->now);
    book->now.project = project;
    book->now.first_tie = book->tie_count;
    book->seen_fields = 0;
    book->is_closed = false;
    if (book->token.kind == JP_BEGIN_OBJ) {
        if (!read_object(book)) return book->code == LAKETICKETS_UNREAD ? LAKETICKETS_UNREAD : LAKETICKETS_NO_LIST;
    } else if (!skip_value(book)) {
        return book->code == LAKETICKETS_UNREAD ? LAKETICKETS_UNREAD : LAKETICKETS_NO_LIST;
    }
    return finish_element(book, project);
}

static laketickets_code list_fault(const laketickets_book *book) {
    return book->code == LAKETICKETS_UNREAD ? LAKETICKETS_UNREAD : LAKETICKETS_NO_LIST;
}

static bool bad_args(const laketickets_book *book, uint32_t project, const laketickets_source *source) {
    return book == NULL || source == NULL || source->read == NULL || project >= book->project_count;
}

laketickets_code laketickets_read(laketickets_book *book, uint32_t project, const laketickets_source *source) {
    jpull_limits_t limits = jpull_limits_default();
    if (bad_args(book, project, source)) return LAKETICKETS_NO_LIST;
    limits.skip_overlong = true;
    book->code = LAKETICKETS_DONE;
    book->source = *source;
    if (!jpull_init(&book->pull, book->text, sizeof book->text, &limits)) return LAKETICKETS_NO_LIST;
    if (next_token(book) != JP_BEGIN_ARR) return list_fault(book);
    while (next_token(book) != JP_END_ARR) {
        if (book->token.kind == JP_ERROR || book->token.kind == JP_END) return list_fault(book);
        laketickets_code code = read_element(book, project);
        if (code != LAKETICKETS_DONE) return code;
    }
    return next_token(book) == JP_END ? LAKETICKETS_DONE : list_fault(book);
}
