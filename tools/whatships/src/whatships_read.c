#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/whatships/whatships.h"

enum { WORDS_MOST = 4, HEX = 16, DIGITS_A_BYTE = 2, COMMIT_DIGITS = 40 };

static bool is_word(core_str_t word) {
    for (size_t index = 0; index < word.len; index++) {
        if (word.ptr[index] <= ' ' || word.ptr[index] > '~') return false;
    }
    return word.len > 0;
}

static bool is_hex(core_str_t word, size_t digits) {
    for (size_t index = 0; index < word.len; index++) {
        if (core_parse_hex_nibble(word.ptr[index]) < 0 || core_ascii_lower(word.ptr[index]) != word.ptr[index]) return false;
    }
    return word.len == digits;
}

static bool split(core_str_t line, const char *kind, core_str_t *words, uint32_t count) {
    bool goes_on = true;
    for (uint32_t index = 0; index < count; index++) {
        if (!goes_on) return false;
        goes_on = core_str_split_once(line, core_str_from_cstr(" "), &words[index], &line);
        if (!is_word(words[index])) return false;
    }
    return !goes_on && core_str_eq(words[0], core_str_from_cstr(kind));
}

static bool take_digest(core_str_t word, relclass_digest *digest) {
    const relclass_digest not_known = {{0}};
    if (!is_hex(word, (size_t)RELCLASS_DIGEST_BYTES * DIGITS_A_BYTE)) return false;
    for (size_t index = 0; index < RELCLASS_DIGEST_BYTES; index++) {
        int high = core_parse_hex_nibble(word.ptr[DIGITS_A_BYTE * index]);
        int low = core_parse_hex_nibble(word.ptr[DIGITS_A_BYTE * index + 1u]);
        digest->bytes[index] = (high * HEX + low) & UINT8_MAX;
    }
    return memcmp(digest, &not_known, sizeof not_known) != 0;
}

static bool take_app(core_str_t line, whatships_shot *shot) {
    core_str_t words[WORDS_MOST];
    const whatships_app *last = shot->app_count == 0 ? NULL : &shot->apps[shot->app_count - 1u];
    whatships_app *app = &shot->apps[shot->app_count];
    if (shot->app_count == WHATSHIPS_APPS || !split(line, "app", words, 3)) return false;
    if (last != NULL && (last->rooms == 0 || whatships_order(last->name, words[1]) >= 0)) return false;
    *app = (whatships_app){.name = words[1], .first = shot->part_count};
    shot->app_count++;
    return take_digest(words[2], &app->digest);
}

static bool take_room(core_str_t line, whatships_app *app) {
    core_str_t words[WORDS_MOST];
    uint64_t bytes;
    if (app->rooms == WHATSHIPS_ROOMS || app->count != 0 || !split(line, "room", words, 2)) return false;
    if (!core_parse_u64(words[1], &bytes) || bytes > UINT64_MAX - app->room_bytes) return false;
    app->room_bytes += bytes;
    app->rooms++;
    return true;
}

static bool is_label(core_str_t word) {
    const size_t colon = core_str_find(word, core_str_from_cstr(":"));
    return colon != CORE_NPOS && colon > 0 && colon + 1u < word.len && word.ptr[0] != '/' && word.ptr[colon - 1u] != '/';
}

static bool follows(const whatships_part *last, const core_str_t *words, whatships_app *app) {
    const int systems = last == NULL ? -1 : whatships_order(last->system, words[1]);
    if (systems > 0 || (systems == 0 && whatships_order(last->label, words[2]) >= 0)) return false;
    if (systems != 0 && !core_str_eq(words[1], core_str_from_cstr("-"))) app->systems++;
    return app->systems <= WHATSHIPS_SYSTEMS;
}

static bool take_part(core_str_t line, whatships_shot *shot, whatships_app *app) {
    core_str_t words[WORDS_MOST];
    const whatships_part *last = app->count == 0 ? NULL : &shot->parts[shot->part_count - 1u];
    whatships_part *part = &shot->parts[shot->part_count];
    if (shot->part_count == WHATSHIPS_PARTS || app->rooms == 0 || !split(line, "part", words, WORDS_MOST)) return false;
    if (!is_label(words[2]) || !follows(last, words, app)) return false;
    part->system = words[1];
    part->label = words[2];
    app->count++;
    shot->part_count++;
    return take_digest(words[3], &part->digest);
}

static bool take_line(core_str_t line, whatships_shot *shot) {
    whatships_app *app = shot->app_count == 0 ? NULL : &shot->apps[shot->app_count - 1u];
    if (core_str_starts_with(line, core_str_from_cstr("app "))) return take_app(line, shot);
    if (app == NULL) return false;
    return core_str_starts_with(line, core_str_from_cstr("room ")) ? take_room(line, app) : take_part(line, shot, app);
}

static bool take_head(core_str_t line, whatships_shot *shot) {
    core_str_t words[WORDS_MOST];
    if (!split(line, "ships", words, 3) || !core_str_eq(words[1], core_str_from_cstr("1"))) return false;
    shot->commit = words[2];
    return is_hex(words[2], COMMIT_DIGITS);
}

static bool next_line(core_str_t *text, core_str_t *line) {
    return core_str_split_once(*text, core_str_from_cstr("\n"), line, text);
}

uint32_t whatships_read(core_str_t text, whatships_shot *shot) {
    core_str_t line;
    uint32_t number = 1;
    bool goes_on = next_line(&text, &line) && take_head(line, shot);
    shot->app_count = 0;
    shot->part_count = 0;
    while (goes_on) {
        number++;
        goes_on = next_line(&text, &line);
        if (goes_on && core_str_eq(line, core_str_from_cstr("end"))) {
            return text.len == 0 && shot->app_count > 0 && shot->apps[shot->app_count - 1u].rooms > 0 ? 0 : number;
        }
        goes_on = goes_on && take_line(line, shot);
    }
    return number;
}
