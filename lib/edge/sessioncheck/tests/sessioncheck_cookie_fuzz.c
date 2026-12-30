#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/edge/sessioncheck/tests/sessioncheck_kit.h"

enum { ROOM = 4096, PLACES = 4, GOOD_BEFORE = 1, GOOD_AFTER = 2, GOOD_AROUND = 3 };

typedef struct text_room {
    char text[ROOM];
    size_t len;
} text_room;

static const char head_start[] = "GET / HTTP/1.1\r\nCookie: ";
static const char head_end[] = "\r\n\r\n";
static const char good_pair[] = "__Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8";
static const char other_pair[] = "__Host-door=4OHi4-Tl5ufo6err7O3u7_Dx8vP09fb3-Pn6-_z9_v8";
static const char name[] = "__Host-door";
static text_room line_room;
static text_room head_room;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void put(text_room *room, const void *bytes, size_t len) {
    size_t free_len = sizeof room->text - room->len;
    size_t taken = len < free_len ? len : free_len;
    if (taken > 0) {
        memcpy(room->text + room->len, bytes, taken);
        room->len += taken;
    }
}

static void put_text(text_room *room, const char *text) { put(room, text, strlen(text)); }

static size_t times(core_str_t text, const char *word) {
    core_str_t tail = text;
    size_t count = 0;
    while (core_str_split_once(tail, core_str_from_cstr(word), NULL, &tail)) {
        count++;
    }
    return count;
}

static core_str_t line_of(const uint8_t *data, size_t size) {
    uint32_t place = data[0] % PLACES;
    line_room.len = 0;
    if (place == GOOD_BEFORE || place == GOOD_AROUND) {
        put_text(&line_room, good_pair);
    }
    put(&line_room, data + 1, size - 1);
    if (place == GOOD_AFTER || place == GOOD_AROUND) {
        put_text(&line_room, good_pair);
    }
    return (core_str_t){line_room.text, line_room.len};
}

static void check_open(const sessioncheck_kit_world *world, core_str_t line) {
    require(world->person.person == SESSIONCHECK_KIT_ANNA || world->person.person == SESSIONCHECK_KIT_BORIS);
    require(times(line, good_pair) + times(line, other_pair) >= 1);
    require(times(line, "; __Host-door=") + times(line, ";__Host-door=") <= 1);
}

static size_t whole_pairs(core_str_t line) {
    core_str_t tail = line;
    core_str_t pair;
    size_t count = 0;
    bool more = true;
    while (more) {
        more = core_str_split_once(tail, core_str_from_cstr(";"), &pair, &tail);
        count += core_str_starts_with(core_str_trim(pair), core_str_from_cstr(good_pair)) ? 1u : 0u;
    }
    return count;
}

static bool check_run(core_str_t line, bool alone) {
    sessioncheck_kit_world *world = sessioncheck_kit_fresh();
    bool opened;
    world->request.cookie = (sessioncheck_field){.value = line, .count = 1};
    world->request.reading = true;
    opened = sessioncheck_run(&world->setup, &world->request, &world->person);
    require(opened || sessioncheck_kit_nobody(world));
    require(opened || !alone);
    if (opened) {
        check_open(world, line);
    }
    return opened && world->person.person == SESSIONCHECK_KIT_ANNA;
}

static core_str_t whole_head(void) { return (core_str_t){head_room.text, head_room.len}; }

static void check_wipe(core_str_t line, bool opened) {
    unsigned char *bytes = (unsigned char *)head_room.text;
    core_str_t head;
    size_t pairs;
    bool cut;
    head_room.len = 0;
    put_text(&head_room, head_start);
    put(&head_room, line.ptr, line.len);
    put_text(&head_room, head_end);
    cut = head_room.len == sizeof head_room.text;
    (void)core_str_split_once(whole_head(), core_str_from_cstr(head_end), &head, NULL);
    pairs = whole_pairs((core_str_t){head.ptr + sizeof head_start - 1u, head.len - (sizeof head_start - 1u)});
    sessioncheck_wipe(bytes, head_room.len);
    require(times(head, good_pair) == 0);
    require(!opened || cut || times(line, "\n") != 0 || times(whole_head(), sessioncheck_kit_signs_anna) == 0);
    require(pairs != 1 || times(head, name) > 1 || times(whole_head(), sessioncheck_kit_signs_anna) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t line;
    bool opened;
    if (size < 1) {
        return 0;
    }
    line = line_of(data, size);
    opened = check_run(line, size == 1 && (data[0] % PLACES == GOOD_BEFORE || data[0] % PLACES == GOOD_AFTER));
    check_wipe(line, opened);
    return 0;
}
