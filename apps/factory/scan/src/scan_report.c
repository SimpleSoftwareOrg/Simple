#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/scan/scan_report.h"

typedef enum { SCAN_JOIN_ALL = 0, SCAN_JOIN_VALUES, SCAN_JOIN_NAMED } scan_join;

enum { SCAN_LEVEL_ROOT = 1, SCAN_LEVEL_CHECK = 3 };

typedef struct scan_choice {
    const char *name;
    scan_join join;
    bool open;
} scan_choice;

static const char scan_checks[] = "checks";
static const char scan_command[] = "command";

static const scan_choice scan_choices[] = {
    {.join = SCAN_JOIN_ALL},
    {.join = SCAN_JOIN_VALUES},
    {.join = SCAN_JOIN_NAMED, .name = scan_command},
    {.join = SCAN_JOIN_NAMED, .name = "item"},
    {.join = SCAN_JOIN_NAMED, .name = "answer"},
    {.join = SCAN_JOIN_NAMED, .name = "note"},
};

static const char scan_patch_start[] = "diff --git ";

static bool keep(scan_room *room, const char *bytes, size_t len) {
    if (len > sizeof room->text - room->used) return false;
    if (len > 0u) memcpy(room->text + room->used, bytes, len);
    room->used += len;
    return true;
}

static bool is_word(core_str_t text, const char *word) {
    return text.len == strlen(word) && memcmp(text.ptr, word, text.len) == 0;
}

static bool named(const scan_choice *choice, core_str_t name) {
    return choice->join == SCAN_JOIN_NAMED && is_word(name, choice->name);
}

static bool take(scan_room *room, scan_choice *choice, const jpull_tok_t *token) {
    bool name = token->kind == JP_KEY;
    if (name) choice->open = named(choice, token->text);
    if (!name && token->kind != JP_STRING) return true;
    if (name && choice->join != SCAN_JOIN_ALL) return true;
    if (choice->join == SCAN_JOIN_NAMED && !choice->open) return true;
    return keep(room, token->text.ptr, token->text.len);
}

static bool start(scan_room *room, const unsigned char *bytes, size_t len) {
    room->used = 0;
    if (!jpull_init(&room->parser, room->scratch, sizeof room->scratch, NULL)) return false;
    return jpull_feed(&room->parser, (core_str_t){(const char *)bytes, len}, true);
}

static bool join(scan_room *room, scan_choice choice, const unsigned char *bytes, size_t len) {
    jpull_tok_t token;
    if (!start(room, bytes, len)) return false;
    for (size_t count = 0; count <= len + 1u; count++) {
        jpull_kind_t kind = jpull_next(&room->parser, &token);
        if (kind == JP_END) return true;
        if (kind == JP_ERROR || kind == JP_NEED_MORE || !take(room, &choice, &token)) return false;
    }
    return false;
}

static void show_open(scan_room *room) {
    room->shown.depth++;
    if (room->shown.depth != SCAN_LEVEL_CHECK) return;
    room->shown.start = room->used;
    room->shown.command = false;
}

static bool show_text(scan_room *room, core_str_t text) {
    if (room->shown.depth != SCAN_LEVEL_CHECK || !room->shown.checks || !room->shown.command) return true;
    room->used = room->shown.start;
    return keep(room, text.ptr, text.len < SCAN_SHOWN_BYTES ? text.len : SCAN_SHOWN_BYTES);
}

static bool show(scan_room *room, const jpull_tok_t *token) {
    jpull_kind_t kind = token->kind;
    if (kind == JP_KEY && room->shown.depth == SCAN_LEVEL_ROOT) room->shown.checks = is_word(token->text, scan_checks);
    if (kind == JP_KEY && room->shown.depth == SCAN_LEVEL_CHECK) room->shown.command = is_word(token->text, scan_command);
    if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) show_open(room);
    if (kind == JP_END_OBJ || kind == JP_END_ARR) room->shown.depth--;
    return kind != JP_STRING || show_text(room, token->text);
}

bool scan_report_shown(scan_room *room, const unsigned char *bytes, size_t len) {
    jpull_tok_t token;
    if (!start(room, bytes, len)) return false;
    memset(&room->shown, 0, sizeof room->shown);
    for (size_t count = 0; count <= len + 1u; count++) {
        jpull_kind_t kind = jpull_next(&room->parser, &token);
        if (kind == JP_END) return true;
        if (kind == JP_ERROR || kind == JP_NEED_MORE || !show(room, &token)) return false;
    }
    return false;
}

typedef struct scan_matcher {
    const scan_key *key;
    const scan_tokens *tokens;
} scan_matcher;

static bool scan_matcher_holds(scan_matcher matcher, const unsigned char *bytes, size_t len) {
    if (matcher.tokens != NULL) return scan_tokens_hold(matcher.tokens, bytes, len);
    return scan_holds(matcher.key, bytes, len);
}

static bool kept_holds(scan_matcher matcher, const scan_room *room) {
    return scan_matcher_holds(matcher, (const unsigned char *)room->text, room->used);
}

static uint8_t scan_report_joins(scan_matcher matcher, scan_room *room, const unsigned char *bytes, size_t len) {
    for (size_t index = 0; index < sizeof scan_choices / sizeof scan_choices[0]; index++) {
        if (!join(room, scan_choices[index], bytes, len)) return SCAN_UNCHECKED;
        if (kept_holds(matcher, room)) return SCAN_FOUND;
    }
    if (!scan_report_shown(room, bytes, len)) return SCAN_UNCHECKED;
    return kept_holds(matcher, room) ? SCAN_FOUND : SCAN_CLEAN;
}

static uint8_t scan_report_run(scan_matcher matcher, scan_room *room, const unsigned char *bytes, size_t len) {
    if ((matcher.key == NULL && matcher.tokens == NULL) || room == NULL || bytes == NULL) return SCAN_UNCHECKED;
    if (scan_matcher_holds(matcher, bytes, len)) return SCAN_FOUND;
    return len > SCAN_REPORT_MAX ? SCAN_UNCHECKED : scan_report_joins(matcher, room, bytes, len);
}

uint8_t scan_report(const scan_key *key, scan_room *room, const unsigned char *bytes, size_t len) {
    scan_matcher matcher = {.key = key, .tokens = NULL};
    return scan_report_run(matcher, room, bytes, len);
}

uint8_t scan_report_tokens(const scan_tokens *tokens, scan_room *room, const unsigned char *bytes, size_t len) {
    scan_matcher matcher = {.key = NULL, .tokens = tokens};
    return scan_report_run(matcher, room, bytes, len);
}

bool scan_is_patch(const unsigned char *bytes, size_t len) {
    size_t start = sizeof scan_patch_start - 1u;
    return bytes != NULL && len >= start && memcmp(bytes, scan_patch_start, start) == 0;
}
