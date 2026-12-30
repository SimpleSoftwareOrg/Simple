#include "apps/club/app/tests/club_reads_answers.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_reads_calls.h"
#include "apps/club/app/tests/club_reads_log.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"

enum { ARENA_BYTES = 1048576, JSON_BYTES = 65536, ACTION_BYTES = 64 };

const char *const club_reads_files[CLUB_READS_FILES] = {"0-never.txt", "1-owner.txt",    "2-viewer.txt",
                                                        "3-staff.txt", "4-newcomer.txt", "5-reader.txt",
                                                        "6-removed.txt"};

static _Alignas(16) unsigned char arena_bytes[ARENA_BYTES];
static char json[JSON_BYTES];

static void put(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static void put_rows(core_buf_t *out, core_str_t text) {
    core_str_t rest = text;
    while (rest.len > 0u) {
        core_str_t row;
        (void)core_str_split_once(rest, core_str_from_cstr("\n"), &row, &rest);
        if (row.len == 0u) continue;
        put(out, "> ");
        club_reads_put_named(out, row);
        put(out, "\n");
    }
}

static void put_json(core_buf_t *out, core_str_t key, const json_value_t *value) {
    core_buf_t room;
    (void)core_buf_init(&room, json, sizeof json);
    core_buf_put_str(&room, key);
    core_buf_put_char(&room, ' ');
    if (!json_write(&room, value)) put(out, "!");
    put_rows(out, core_buf_str(&room));
}

static void put_part(core_buf_t *out, const json_value_t *part) {
    core_str_t type = {0};
    core_str_t text = {0};
    (void)json_get_str(json_obj_get(part, core_str_from_cstr("type")), &type);
    if (json_len(part) == 2u && core_str_eq(type, core_str_from_cstr("text")) &&
        json_get_str(json_obj_get(part, core_str_from_cstr("text")), &text)) {
        put_rows(out, text);
        return;
    }
    put_json(out, core_str_from_cstr("content"), part);
}

static void put_result(core_buf_t *out, const json_value_t *result) {
    const json_value_t *content = json_obj_get(result, core_str_from_cstr("content"));
    for (size_t index = 0; index < json_len(content); index++) put_part(out, json_at(content, index));
    for (size_t index = 0; index < json_len(result); index++) {
        core_str_t key = json_key_at(result, index);
        if (core_str_eq(key, core_str_from_cstr("content")) || core_str_eq(key, core_str_from_cstr("isError"))) continue;
        put_json(out, key, json_at(result, index));
    }
}

static bool put_answer(core_buf_t *out, core_str_t answer) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    const json_value_t *result;
    bool error = false;
    if (!core_arena_init(&arena, arena_bytes, sizeof arena_bytes)) return false;
    if (json_parse(&arena, answer, NULL, (json_output_t){&root, NULL}) != JSON_OK) return false;
    result = json_obj_get(root, core_str_from_cstr("result"));
    (void)json_get_bool(json_obj_get(result, core_str_from_cstr("isError")), &error);
    put(out, error || result == NULL ? "answer error\n" : "answer shown\n");
    if (result == NULL) put_json(out, core_str_from_cstr("error"), json_obj_get(root, core_str_from_cstr("error")));
    if (result != NULL) put_result(out, result);
    return true;
}

static bool put_call(core_buf_t *out, uint32_t person, const club_reads_row *call) {
    put(out, call->erased ? "erased " : "call ");
    put(out, call->family);
    put(out, " ");
    put(out, call->arguments);
    put(out, "\n");
    return put_answer(out, club_reads_ask(person, call->family, call->arguments));
}

bool club_reads_write(uint32_t file, core_buf_t *out) {
    for (uint32_t index = 0; file == 0u && index < CLUB_READS_NEVER_WORDS; index++) {
        put(out, "never ");
        put(out, club_reads_never_words[index]);
        put(out, "\n");
    }
    if (file == 0u) {
        put(out, "hidden <profile-erased>\n");
        return !core_buf_overflow(out);
    }
    put(out, "person ");
    put(out, club_reads_people[file - 1u].name);
    put(out, "\n");
    for (size_t index = 0; index < CLUB_READS_ROW_COUNT; index++) {
        if (!put_call(out, file - 1u, &club_reads_rows[index])) return false;
    }
    return !core_buf_overflow(out);
}

bool club_reads_asked(const char *family, const char *action) {
    char wanted[ACTION_BYTES];
    int written = snprintf(wanted, sizeof wanted, "\"action\":\"%s\"", action);
    if (written <= 0 || (size_t)written >= sizeof wanted) return false;
    for (size_t index = 0; index < CLUB_READS_ROW_COUNT; index++) {
        if (strcmp(club_reads_rows[index].family, family) == 0 && strncmp(club_reads_rows[index].arguments, wanted, (size_t)written) == 0) return true;
    }
    return false;
}
