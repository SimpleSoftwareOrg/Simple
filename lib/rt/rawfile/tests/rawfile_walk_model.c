#include <string.h>

#include "lib/rt/rawfile/tests/rawfile_fixture.h"
#include "lib/rt/rawfile/tests/rawfile_walk_model.h"

typedef struct model_walk {
    const walk_model_image *image;
    uint32_t start;
    uint64_t number;
} model_walk;

static uint32_t load32(const unsigned char *bytes) {
    return bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

static uint64_t load64(const unsigned char *bytes) {
    return load32(bytes) | ((uint64_t)load32(bytes + 4) << 32);
}

static void store32(unsigned char *bytes, uint32_t value) {
    for (uint32_t index = 0; index < 4; index++) bytes[index] = (value >> (8 * index)) & 0xFFu;
}

static void store64(unsigned char *bytes, uint64_t value) {
    for (uint32_t index = 0; index < 8; index++) bytes[index] = (value >> (8 * index)) & 0xFFu;
}

bool walk_model_start(walk_model_image *image) {
    static rawfile file;
    if (!fixture_start() || !fixture_make_file(&file, 0, 0)) return false;
    if (!fixture_read(0, image->bytes, RAWFILE_HEADER_BYTES)) return false;
    image->size = RAWFILE_HEADER_BYTES;
    image->group_max = load32(image->bytes + 16);
    image->value = load64(image->bytes + 24);
    image->number = 0;
    image->next_seq = 1;
    return image->group_max == FIXTURE_GROUP_MAX;
}

uint32_t walk_model_group_bytes(uint32_t events, uint32_t len) {
    return events * rawfile_event_bytes(RAWFILE_EVENT, len) + RAWFILE_COMMIT_BYTES;
}

static bool put_commit(walk_model_image *image, uint32_t group_bytes, uint32_t events) {
    unsigned char *commit = image->bytes + image->size;
    memset(commit, 0, RAWFILE_COMMIT_BYTES);
    image->number++;
    store32(commit + 4, RAWFILE_COMMIT_BYTES);
    commit[10] = RAWFILE_COMMIT;
    store32(commit + 16, group_bytes);
    store32(commit + 20, events);
    store64(commit + 24, image->number);
    store64(commit + 32, image->value);
    image->size += RAWFILE_COMMIT_BYTES;
    return rawfile_seal(commit, RAWFILE_COMMIT_BYTES);
}

bool walk_model_group(walk_model_image *image, uint32_t events, uint32_t len) {
    uint32_t first = image->size;
    uint32_t bytes = walk_model_group_bytes(events, len);
    if (bytes - RAWFILE_COMMIT_BYTES > image->group_max || bytes > sizeof image->bytes - first) return false;
    for (uint32_t index = 0; index < events; index++) {
        uint32_t left = first + bytes - image->size;
        uint32_t made = fixture_put_sized(image->bytes + image->size, left, image->next_seq, len);
        if (made == 0) return false;
        image->size += made;
        image->next_seq++;
    }
    return put_commit(image, image->size - first, events);
}

bool walk_model_visit(void *context, const rawfile_record *record) {
    walk_model_answer *answer = context;
    const walk_model_image *image = answer->image;
    if (answer->count >= WALK_MODEL_SEEN) return false;
    answer->seen[answer->count] = (walk_model_seen){record->offset, record->group, record->head.seq, record->size, record->type};
    answer->count++;
    if (record->offset + record->size > image->size) answer->wrong_bytes++;
    else if (memcmp(record->bytes, image->bytes + record->offset, record->size) != 0) answer->wrong_bytes++;
    return true;
}

static uint32_t window_of(const model_walk *walk) {
    uint32_t left = walk->image->size - walk->start;
    uint32_t limit = walk->image->group_max + RAWFILE_COMMIT_BYTES;
    return left < limit ? left : limit;
}

static bool closes(const model_walk *walk, uint32_t position, uint32_t records) {
    const unsigned char *commit = walk->image->bytes + walk->start + position;
    return load32(commit + 16) == position && load32(commit + 20) == records &&
           load64(commit + 24) == walk->number + 1 && load64(commit + 32) == walk->image->value;
}

static bool closed_group(const model_walk *walk, uint32_t *bytes) {
    const unsigned char *group = walk->image->bytes + walk->start;
    uint32_t want = window_of(walk);
    uint32_t records = 0;
    rawfile_record record;
    *bytes = 0;
    while (*bytes < want && rawfile_parse(group + *bytes, want - *bytes, walk->start + *bytes, &record)) {
        if (record.type == RAWFILE_COMMIT) return closes(walk, *bytes, records);
        records++;
        *bytes += record.size;
    }
    return false;
}

static void see_group(const model_walk *walk, uint32_t bytes, walk_model_answer *answer) {
    uint32_t position = 0;
    rawfile_record record;
    while (position < bytes) {
        uint32_t offset = walk->start + position;
        if (!rawfile_parse(walk->image->bytes + offset, bytes - position, offset, &record)) return;
        record.group = walk->start;
        if (!walk_model_visit(answer, &record)) return;
        position += record.size;
    }
}

static bool commit_in_tail(const model_walk *walk) {
    const walk_model_image *image = walk->image;
    rawfile_record record;
    for (uint32_t offset = walk->start; offset + RAWFILE_COMMIT_BYTES <= image->size; offset += 8) {
        if (!rawfile_parse(image->bytes + offset, image->size - offset, offset, &record)) continue;
        if (record.type == RAWFILE_COMMIT && load64(image->bytes + offset + 32) == image->value) return true;
    }
    return false;
}

static void end_walk(const model_walk *walk, walk_model_answer *answer) {
    uint32_t left = walk->image->size - walk->start;
    bool fresh = walk->start == RAWFILE_HEADER_BYTES && left > RAWFILE_FIRST_GROUP_MAX;
    bool longer = left > walk->image->group_max + RAWFILE_COMMIT_BYTES;
    answer->end = walk->start;
    answer->groups = walk->number;
    answer->result = fresh || longer || commit_in_tail(walk) ? RAWFILE_CORRUPT : RAWFILE_OK;
    answer->torn_bytes = answer->result == RAWFILE_OK ? left : 0;
}

void walk_model_expect(const walk_model_image *image, walk_model_answer *answer) {
    model_walk walk = {image, RAWFILE_HEADER_BYTES, 0};
    uint32_t bytes = 0;
    memset(answer, 0, sizeof *answer);
    answer->image = image;
    while (walk.start < image->size && closed_group(&walk, &bytes)) {
        see_group(&walk, bytes, answer);
        walk.start += bytes + RAWFILE_COMMIT_BYTES;
        walk.number++;
    }
    end_walk(&walk, answer);
}

bool walk_model_prefix(const walk_model_answer *expected, const walk_model_answer *actual) {
    if (actual->count > expected->count || actual->wrong_bytes != 0) return false;
    return memcmp(expected->seen, actual->seen, actual->count * sizeof actual->seen[0]) == 0;
}

bool walk_model_same(const walk_model_answer *expected, const walk_model_answer *actual) {
    if (!walk_model_prefix(expected, actual) || expected->count != actual->count) return false;
    return expected->result == actual->result && expected->groups == actual->groups && expected->end == actual->end &&
           expected->torn_bytes == actual->torn_bytes;
}
