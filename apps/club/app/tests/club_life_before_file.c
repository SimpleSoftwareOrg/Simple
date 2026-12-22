#include "apps/club/app/tests/club_life_before.h"

#include <string.h>

#include "apps/club/app/club_life_before_log.h"
#include "apps/club/app/club_life_before_notes.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "lib/fmt/inflate/inflate.h"

enum {
    BEFORE_LOG_ROOM = 4194304,
    BEFORE_LINE_ROOM = 96,
    BEFORE_LINE_FIELDS = 4
};

typedef struct before_room {
    size_t used;
    unsigned char bytes[BEFORE_LOG_ROOM];
} before_room;

static before_room before_log;
static inflate_state before_inflate;

static bool before_was(unsigned number, club_life_was *was) {
    static const club_life_was all[] = {
        CLUB_LIFE_WAS_LIVE, CLUB_LIFE_WAS_PLANNED, CLUB_LIFE_WAS_APPROVED, CLUB_LIFE_WAS_STALE, CLUB_LIFE_WAS_DRAFT,
    };
    if (number >= sizeof all / sizeof all[0]) return false;
    *was = all[number];
    return true;
}

static bool before_line(const char *line, club_life_before *before) {
    club_life_before_post *post = &before->posts[before->count];
    long long number = 0;
    unsigned was = 0;
    if (before->version[0] == '\0') {
        if (sscanf(line, "%47s %lld", before->version, &number) != 2) return false;
        before->stopped_utc = number;
        return true;
    }
    if (before->count >= CLUB_LIFE_BEFORE_POSTS) return false;
    if (sscanf(line, "%u %lld %32s %15[^\n]", &was, &number, post->post, post->key) != BEFORE_LINE_FIELDS) return false;
    post->due_utc = number;
    before->count++;
    return before_was(was, &post->was);
}

bool club_life_before_read(core_str_t notes, club_life_before *before) {
    char line[BEFORE_LINE_ROOM];
    size_t used = 0;
    memset(before, 0, sizeof *before);
    for (size_t index = 0; index < notes.len; index++) {
        if (notes.ptr[index] != '\n') {
            if (used + 1u >= sizeof line) return false;
            line[used] = notes.ptr[index];
            used++;
            continue;
        }
        line[used] = '\0';
        used = 0;
        if (!before_line(line, before)) return false;
    }
    return used == 0 && before->count > 0;
}

static bool before_keep(void *context, const uint8_t *bytes, size_t length) {
    before_room *room = context;
    if (length > sizeof room->bytes - room->used) return false;
    memcpy(room->bytes + room->used, bytes, length);
    room->used += length;
    return true;
}

static bool before_unpack(void) {
    inflate_request request = {.input = club_life_before_log, .input_length = club_life_before_log_len,
                               .output_limit = BEFORE_LOG_ROOM, .sink = before_keep, .context = &before_log};
    before_log.used = 0;
    return inflate_stream(&before_inflate, &request) == INFLATE_OK && before_log.used > 0;
}

bool club_life_before_open(club_life_before *before, uint32_t has, uint32_t down_s) {
    club_life_log log = {0};
    if (!before_unpack()) return false;
    if (!club_life_before_read((core_str_t){(const char *)club_life_before_notes, club_life_before_notes_len}, before)) return false;
    log = (club_life_log){.bytes = before_log.bytes, .count = before_log.used, .wall_s = before->stopped_utc + down_s};
    club_order_world_clear();
    for (uint32_t number = 1; number <= CLUB_LIFE_BEFORE_EVENTS; number++) {
        (void)club_life_before_world(number);
    }
    return club_life_start_on(&log, has);
}
