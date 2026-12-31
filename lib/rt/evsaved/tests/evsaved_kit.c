#include "lib/rt/evsaved/tests/evsaved_kit.h"
#include "lib/sim/testfit/testfit.h"

#include <stddef.h>
#include <string.h>

enum { DISK_FILES = 4, DISK_BYTES = 262144, STORE_BYTES = DISK_BYTES + 65536, SHORT_BYTES = 100, BYTE_BITS = 8 };

typedef struct evsaved_kit_seat {
    uint32_t place;
    uint32_t bytes;
} evsaved_kit_seat;

static const evsaved_kit_seat SMALL_SEATS[] = {{128, 72}};
static const evsaved_kit_seat THREE_SEATS[] = {{128, 64}, {200, 5064}, {5272, 168}};
static const unsigned char SMALL_PART[] = {1, 2, 3};
static const evsaved_input SMALL_INPUT = {{"abc", 3}, SMALL_PART, sizeof SMALL_PART};

static _Alignas(16) unsigned char kit_store[STORE_BYTES];
static unsigned char kit_window[EVSAVED_WINDOW_MOST];
static unsigned char kit_image[EVSAVED_KIT_IMAGE_BYTES];
static unsigned char kit_room[EVSAVED_KIT_IMAGE_BYTES];
static unsigned char kit_long[EVSAVED_KIT_LONG_BYTES];
static unsigned char kit_short[SHORT_BYTES];
static simfs_t kit_disk;
static const evsaved_input THREE_INPUTS[EVSAVED_KIT_THREE] = {
    {{"empty", 5}, NULL, 0},
    {{"long", 4}, kit_long, sizeof kit_long},
    {{"short", 5}, kit_short, sizeof kit_short},
};

bool evsaved_kit_start(void) {
    for (uint32_t index = 0; index < sizeof kit_long; index++) kit_long[index] = testfit_low_u8(index * 7u);
    for (uint32_t index = 0; index < sizeof kit_short; index++) kit_short[index] = testfit_low_u8(index);
    if (simfs_storage_bytes(DISK_FILES, DISK_BYTES) > sizeof kit_store) return false;
    return simfs_init(&kit_disk, (simfs_storage){kit_store, sizeof kit_store}, DISK_FILES, DISK_BYTES);
}

simfs_t *evsaved_kit_disk(void) {
    return &kit_disk;
}

bool evsaved_kit_fault(simfs_fault_kind_t kind, uint64_t arg) {
    simfs_fault_t fault = {kind, arg};
    return simfs_fault(&kit_disk, &fault);
}

bool evsaved_kit_reader(evsaved *saved, uint32_t window_bytes) {
    memset(kit_window, 0xA5, sizeof kit_window);
    return evsaved_init(saved, simfs_port(&kit_disk), kit_window, window_bytes);
}

evsaved_rc evsaved_kit_look(evsaved *saved, uint32_t key_first, evsaved_head *found) {
    evsaved_head wanted = evsaved_kit_head(0, 0, key_first);
    if (!evsaved_kit_reader(saved, EVSAVED_KIT_WINDOW)) return EVSAVED_ARG;
    return evsaved_find(saved, wanted.key, found);
}

unsigned char *evsaved_kit_image(void) {
    return kit_image;
}

static core_str_t file_named(uint32_t file) {
    return core_str_from_cstr(file == 0u ? "saved.0" : "saved.1");
}

uint32_t evsaved_kit_load(uint32_t file) {
    size_t bytes = 0;
    simfs_read read = {kit_image, sizeof kit_image, &bytes};
    memset(kit_image, 0, sizeof kit_image);
    if (simfs_read_all(&kit_disk, file_named(file), &read) != PORTS_KFS_OK) return 0;
    return testfit_u32(bytes);
}

bool evsaved_kit_store(uint32_t file, uint32_t count) {
    ports_kfs_t port = simfs_port(&kit_disk);
    return port.ops->replace(port.ctx, file_named(file), (ports_bytes_t){kit_image, count}, EVSAVED_FILE_MODE) == PORTS_KFS_OK;
}

void evsaved_kit_lay(uint32_t place, uint64_t value, uint32_t width) {
    for (uint32_t index = 0; index < width; index++) kit_image[place + index] = (value >> (BYTE_BITS * index)) & 0xFFu;
}

void evsaved_kit_seal(uint32_t count) {
    bool small = count == EVSAVED_KIT_SMALL_BYTES;
    const evsaved_kit_seat *seats = small ? SMALL_SEATS : THREE_SEATS;
    uint32_t head_sum = evsaved_kit_sum(kit_image, 124);
    uint32_t end = count - EVSAVED_END_BYTES;
    if (!small && count != EVSAVED_KIT_THREE_BYTES) return;
    for (uint32_t index = 0; index < (small ? 1u : EVSAVED_KIT_THREE); index++) {
        evsaved_kit_lay(seats[index].place + seats[index].bytes, evsaved_kit_sum(kit_image + seats[index].place, seats[index].bytes), 4);
    }
    evsaved_kit_lay(124, head_sum, 4);
    evsaved_kit_lay(end + 20u, head_sum, 4);
    evsaved_kit_lay(end + 28u, evsaved_kit_sum(kit_image + end, 28), 4);
}

uint64_t evsaved_kit_group_in(uint32_t file) {
    return evsaved_kit_load(file) == 0u ? 0u : evsaved_kit_number(kit_image + 24, 8);
}

evsaved_head evsaved_kit_head(uint64_t group, uint32_t parts, uint32_t key_first) {
    evsaved_head head = {EVSAVED_KIT_OFFSET, group, EVSAVED_KIT_RECORDS, EVSAVED_KIT_GROUP_CRC, parts, {0}};
    for (uint32_t index = 0; index < EVSAVED_KEY_BYTES; index++) head.key[index] = testfit_low_u8(key_first + index);
    return head;
}

const evsaved_input *evsaved_kit_small(void) {
    return &SMALL_INPUT;
}

const evsaved_input *evsaved_kit_three(void) {
    return THREE_INPUTS;
}

evsaved_rc evsaved_kit_put(evsaved *saved, const evsaved_input *part) {
    evsaved_rc result = EVSAVED_MORE;
    while (result == EVSAVED_MORE) result = evsaved_part(saved, part);
    return result;
}

evsaved_rc evsaved_kit_finish(evsaved *saved) {
    evsaved_rc result = EVSAVED_MORE;
    while (result == EVSAVED_MORE) result = evsaved_end(saved);
    return result;
}

evsaved_rc evsaved_kit_write(evsaved *saved, const evsaved_head *head, const evsaved_input *parts) {
    evsaved_rc result = evsaved_begin(saved, head);
    for (uint32_t index = 0; index < head->parts && result == EVSAVED_OK; index++) result = evsaved_kit_put(saved, &parts[index]);
    return result == EVSAVED_OK ? evsaved_kit_finish(saved) : result;
}

evsaved_rc evsaved_kit_save(evsaved *saved, uint64_t group, uint32_t key_first) {
    evsaved_head head = evsaved_kit_head(group, EVSAVED_KIT_THREE, key_first);
    return evsaved_kit_write(saved, &head, THREE_INPUTS);
}

static bool make_file(uint32_t parts, const evsaved_input *inputs) {
    evsaved_head head = evsaved_kit_head(EVSAVED_KIT_GROUP, parts, 1);
    evsaved_head found;
    evsaved saved;
    if (!evsaved_kit_start() || evsaved_kit_look(&saved, 1, &found) != EVSAVED_NONE) return false;
    return evsaved_kit_write(&saved, &head, inputs) == EVSAVED_OK;
}

bool evsaved_kit_make_small(void) {
    return make_file(1, &SMALL_INPUT) && evsaved_kit_load(0) == EVSAVED_KIT_SMALL_BYTES;
}

bool evsaved_kit_make_three(void) {
    return make_file(EVSAVED_KIT_THREE, THREE_INPUTS) && evsaved_kit_load(0) == EVSAVED_KIT_THREE_BYTES;
}

bool evsaved_kit_holds(evsaved *saved, const evsaved_input *part) {
    uint32_t count = 0;
    memset(kit_room, 0xA5, sizeof kit_room);
    if (evsaved_read_part(saved, part->name, (evsaved_room){kit_room, part->count}, &count) != EVSAVED_OK) return false;
    if (count != part->count || kit_room[count] != 0xA5u) return false;
    return count == 0u || memcmp(kit_room, part->bytes, count) == 0;
}

bool evsaved_kit_holds_three(evsaved *saved) {
    bool all = true;
    for (uint32_t index = 0; index < EVSAVED_KIT_THREE; index++) all = all && evsaved_kit_holds(saved, &THREE_INPUTS[index]);
    return all;
}
