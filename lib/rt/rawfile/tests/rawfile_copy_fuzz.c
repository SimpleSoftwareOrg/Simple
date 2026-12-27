#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_copybook.h"
#include "lib/rt/rawfile/tests/rawfile_side.h"

enum { GROUPS = 24, LENGTHS = 8, ROUNDS = 12, CHOICES = 8 };

typedef struct copy_input {
    const uint8_t *data;
    size_t size;
    size_t where;
} copy_input;

static copybook_source g_source;
static walk_model_answer g_full;
static walk_model_answer g_part;
static unsigned char g_piece[WALK_MODEL_IMAGE_BYTES];
static rawfile g_file;
static rawfile_guard g_guard;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t take(copy_input *input) {
    return input->where < input->size ? input->data[input->where++] : 0u;
}

static uint32_t take_wide(copy_input *input) {
    uint32_t high = take(input);
    uint32_t middle = take(input);
    return (high << 16) | (middle << 8) | take(input);
}

static void make_source(copy_input *input) {
    static const uint32_t lengths[LENGTHS] = {0, 20, 20, 200, 200, 2000, 9000, 60000};
    uint32_t groups = 1u + take(input) % GROUPS;
    require(walk_model_start(&g_source.image));
    for (uint32_t index = 0; index < groups; index++) {
        uint32_t shape = take(input);
        if (!walk_model_group(&g_source.image, 1u + shape / LENGTHS % 4u, lengths[shape % LENGTHS])) break;
    }
    require(copybook_places(&g_source));
}

static uint32_t ends_before(uint32_t offset) {
    uint32_t groups = 0;
    while (groups < g_source.count && copybook_end(&g_source, groups + 1u) <= offset) groups++;
    return groups;
}

static bool is_end(uint32_t offset) {
    return copybook_end(&g_source, ends_before(offset)) == offset;
}

static bool change_piece(copy_input *input, uint32_t count) {
    uint32_t change = take(input) & 0xFFu;
    if (count == 0 || change == 0) return false;
    g_piece[take_wide(input) % count] ^= change & 0xFFu;
    return true;
}

static void take_piece(copy_input *input, uint32_t *held) {
    uint32_t choice = take(input) % CHOICES;
    uint32_t from = choice == 0 ? take(input) % (g_source.count + 1u) : *held;
    uint32_t start = copybook_end(&g_source, from);
    uint32_t until = from + take(input) % (g_source.count - from + 1u);
    uint32_t count = copybook_end(&g_source, until) - start;
    bool right = from == *held;
    if (choice == 1) count = take_wide(input) % (g_source.image.size - start + 1u);
    memcpy(g_piece, g_source.image.bytes + start, count);
    if (choice == 2) right = !change_piece(input, count);
    right = count == 0 || (right && is_end(start + count));
    require((copybook_take_bytes(&g_file, g_piece, count) == RAWFILE_OK) == right);
    if (right && count > 0) *held = ends_before(start + count);
}

static uint32_t aside_offset(copy_input *input, uint32_t held) {
    uint32_t choice = take(input) % 4u;
    if (choice == 0) return take_wide(input) % (copybook_end(&g_source, held) + 16u);
    return copybook_end(&g_source, take(input) % (held + 1u));
}

static void put_aside(copy_input *input, uint32_t *held) {
    ports_kfs_t port = fixture_port();
    uint32_t offset = aside_offset(input, *held);
    uint32_t left = ends_before(offset);
    bool right = offset <= copybook_end(&g_source, *held) && is_end(offset);
    uint64_t records = 0;
    (void)port.ops->remove(port.ctx, copybook_side_name());
    require(side_snapshot(port, fixture_name()));
    require(copybook_aside(&g_file, offset, &records) == (right ? RAWFILE_OK : RAWFILE_PLACE));
    require(records == (right ? *held - left : 0u));
    require(side_keeps_every_byte(port, fixture_name(), copybook_side_name()));
    if (right) *held = left;
}

static rawfile_rc open_from(rawfile_place place, walk_model_answer *answer) {
    rawfile_open_args args = fixture_args(&g_guard, NULL);
    rawfile_opened opened;
    args.begin = place;
    args.visit = walk_model_visit;
    args.context = answer;
    memset(answer, 0, sizeof *answer);
    answer->image = &g_source.image;
    return rawfile_open(&g_file, &args, &opened);
}

static rawfile_place some_place(copy_input *input, uint32_t held) {
    rawfile_place place = g_source.places[take(input) % held];
    uint32_t choice = take(input) % CHOICES;
    if (choice == 0) place.offset ^= take_wide(input);
    if (choice == 1) place.group ^= take(input);
    if (choice == 2) place.crc ^= take_wide(input);
    return place;
}

static bool is_place(const rawfile_place *place, uint32_t held) {
    for (uint32_t index = 0; index < held; index++) {
        const rawfile_place *known = &g_source.places[index];
        if (known->offset == place->offset) return known->group == place->group && known->crc == place->crc;
    }
    return false;
}

static void check_part(const rawfile_place *place, uint32_t held) {
    uint64_t begin = place->offset + RAWFILE_COMMIT_BYTES;
    uint32_t skipped = 0;
    while (skipped < g_full.count && g_full.seen[skipped].offset < begin) skipped++;
    require(g_part.count == g_full.count - skipped && g_part.wrong_bytes == 0);
    require(memcmp(g_part.seen, g_full.seen + skipped, g_part.count * sizeof g_part.seen[0]) == 0);
    require(rawfile_synced_end(&g_file) == copybook_end(&g_source, held));
}

static void walk_again(copy_input *input, uint32_t held) {
    rawfile_place place;
    require(open_from((rawfile_place){0, 0, 0}, &g_full) == RAWFILE_OK && g_full.wrong_bytes == 0);
    if (held == 0) return;
    place = some_place(input, held);
    if (is_place(&place, held)) {
        require(open_from(place, &g_part) == RAWFILE_OK);
        check_part(&place, held);
        return;
    }
    require(open_from(place, &g_part) == RAWFILE_PLACE && g_part.count == 0);
    require(open_from((rawfile_place){0, 0, 0}, &g_part) == RAWFILE_OK);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    copy_input input = {data, size, 0};
    uint32_t held = 0;
    make_source(&input);
    require(copybook_begin(&g_source, &g_file, &g_guard));
    for (uint32_t round = 0; round < ROUNDS && input.where < input.size; round++) {
        uint32_t action = take(&input) % 4u;
        if (action < 2) take_piece(&input, &held);
        if (action == 2) put_aside(&input, &held);
        if (action == 3) walk_again(&input, held);
        require(rawfile_is_open(&g_file) && rawfile_synced_end(&g_file) == copybook_end(&g_source, held));
        require(copybook_file_is(&g_source, copybook_end(&g_source, held)));
    }
    return 0;
}
