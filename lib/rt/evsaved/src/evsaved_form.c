#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/evsaved/src/evsaved_internal.h"
#include "lib/rt/rawfile/rawfile.h"

static const unsigned char EVSAVED_HEAD_MAGIC[EVSAVED_MAGIC_BYTES] = {'e', 'v', 's', 'a', 'v', 'e', 'd', '1'};
static const unsigned char EVSAVED_END_MAGIC[EVSAVED_MAGIC_BYTES] = {'e', 'v', 's', 'a', 'v', 'e', 'd', '.'};

void evsaved_head_put(unsigned char *window, const evsaved_head *head) {
    memset(window, 0, EVSAVED_HEAD_BYTES);
    memcpy(window, EVSAVED_HEAD_MAGIC, sizeof EVSAVED_HEAD_MAGIC);
    core_store_le32(window + EVSAVED_VERSION_AT, EVSAVED_VERSION);
    core_store_le32(window + EVSAVED_HEAD_SIZE_AT, EVSAVED_HEAD_BYTES);
    core_store_le64(window + EVSAVED_OFFSET_AT, head->offset);
    core_store_le64(window + EVSAVED_GROUP_AT, head->group);
    core_store_le32(window + EVSAVED_GROUP_CRC_AT, head->group_crc);
    core_store_le32(window + EVSAVED_PARTS_AT, head->parts);
    core_store_le64(window + EVSAVED_RECORDS_AT, head->records);
    memcpy(window + EVSAVED_KEY_AT, head->key, EVSAVED_KEY_BYTES);
    core_store_le32(window + EVSAVED_HEAD_CRC_AT, rawfile_crc32c(window, EVSAVED_HEAD_CRC_AT));
}

static bool evsaved_head_sound(const unsigned char *window) {
    if (memcmp(window, EVSAVED_HEAD_MAGIC, sizeof EVSAVED_HEAD_MAGIC) != 0) return false;
    if (core_load_le32(window + EVSAVED_VERSION_AT) != EVSAVED_VERSION) return false;
    if (core_load_le32(window + EVSAVED_HEAD_SIZE_AT) != EVSAVED_HEAD_BYTES) return false;
    if (core_load_le32(window + EVSAVED_PARTS_AT) > EVSAVED_PARTS_MOST) return false;
    if (!evsaved_all_zero(window, EVSAVED_ZERO_AT, EVSAVED_HEAD_CRC_AT)) return false;
    return core_load_le32(window + EVSAVED_HEAD_CRC_AT) == rawfile_crc32c(window, EVSAVED_HEAD_CRC_AT);
}

bool evsaved_head_read(const unsigned char *window, evsaved_look *look) {
    if (!evsaved_head_sound(window)) return false;
    look->head.offset = core_load_le64(window + EVSAVED_OFFSET_AT);
    look->head.group = core_load_le64(window + EVSAVED_GROUP_AT);
    look->head.group_crc = core_load_le32(window + EVSAVED_GROUP_CRC_AT);
    look->head.parts = core_load_le32(window + EVSAVED_PARTS_AT);
    look->head.records = core_load_le64(window + EVSAVED_RECORDS_AT);
    memcpy(look->head.key, window + EVSAVED_KEY_AT, EVSAVED_KEY_BYTES);
    look->head_crc = core_load_le32(window + EVSAVED_HEAD_CRC_AT);
    return true;
}

void evsaved_end_put(unsigned char *window, uint64_t size, uint32_t parts, uint32_t head_crc) {
    memset(window, 0, EVSAVED_END_BYTES);
    memcpy(window, EVSAVED_END_MAGIC, sizeof EVSAVED_END_MAGIC);
    core_store_le64(window + EVSAVED_END_SIZE_AT, size);
    core_store_le32(window + EVSAVED_END_PARTS_AT, parts);
    core_store_le32(window + EVSAVED_END_HEAD_CRC_AT, head_crc);
    core_store_le32(window + EVSAVED_END_CRC_AT, rawfile_crc32c(window, EVSAVED_END_CRC_AT));
}

bool evsaved_end_read(const unsigned char *window, const evsaved_look *look) {
    if (memcmp(window, EVSAVED_END_MAGIC, sizeof EVSAVED_END_MAGIC) != 0) return false;
    if (core_load_le64(window + EVSAVED_END_SIZE_AT) != look->size) return false;
    if (core_load_le32(window + EVSAVED_END_PARTS_AT) != look->head.parts) return false;
    if (core_load_le32(window + EVSAVED_END_HEAD_CRC_AT) != look->head_crc) return false;
    if (core_load_le32(window + EVSAVED_END_ZERO_AT) != 0u) return false;
    return core_load_le32(window + EVSAVED_END_CRC_AT) == rawfile_crc32c(window, EVSAVED_END_CRC_AT);
}
