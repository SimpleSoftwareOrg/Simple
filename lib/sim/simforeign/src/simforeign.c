#include "lib/sim/simforeign/simforeign.h"

#include <string.h>

enum {
    SIMFOREIGN_CRC_START = 12,
    SIMFOREIGN_CRC_BYTES = 17,
    SIMFOREIGN_WIDTH_START = 16,
    SIMFOREIGN_HEIGHT_START = 20,
    SIMFOREIGN_CRC_PLACE = 29
};

static const unsigned char simforeign_head[SIMFOREIGN_PICTURE_HEAD_BYTES] = {
    0x89u, 0x50u, 0x4eu, 0x47u, 0x0du, 0x0au, 0x1au, 0x0au, 0u, 0u, 0u, 13u, 'I', 'H', 'D', 'R',
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 8u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

static ports_foreign_err simforeign_of(ports_kfs_err_t status) {
    if (status == PORTS_KFS_OK) {
        return PORTS_FOREIGN_OK;
    }
    if (status == PORTS_KFS_E_NOT_FOUND) {
        return PORTS_FOREIGN_E_NOT_FOUND;
    }
    if (status == PORTS_KFS_E_TOO_BIG) {
        return PORTS_FOREIGN_E_TOO_BIG;
    }
    return status == PORTS_KFS_E_ARG || status == PORTS_KFS_E_NAME ? PORTS_FOREIGN_E_ARG : PORTS_FOREIGN_E_IO;
}

static ports_foreign_err simforeign_read_once(void *context, core_str_t name, ports_foreign_room *room) {
    const simforeign *folder = context;
    if (folder == NULL || room == NULL) {
        return PORTS_FOREIGN_E_ARG;
    }
    size_t len = 0u;
    room->len = 0u;
    if (folder->planted != PORTS_FOREIGN_OK) {
        return folder->planted;
    }
    ports_foreign_err status = simforeign_of(folder->files.ops->read_all(folder->files.ctx, name, room->bytes, room->cap, &len));
    if (status == PORTS_FOREIGN_OK) {
        room->len = len;
    }
    return status;
}

static const ports_foreign_ops simforeign_ops = {.read_once = simforeign_read_once};

ports_foreign simforeign_port(simforeign *folder) {
    return (ports_foreign){.ops = &simforeign_ops, .context = folder};
}

static void simforeign_put_word(unsigned char *place, uint32_t value) {
    for (uint32_t step = 0u; step < 4u; step++) {
        place[step] = (value >> (24u - 8u * step)) & UINT8_MAX;
    }
}

static uint32_t simforeign_crc(const unsigned char *bytes, size_t len) {
    uint32_t crc = UINT32_MAX;
    for (size_t index = 0u; index < len; index++) {
        crc ^= bytes[index];
        for (uint32_t bit = 0u; bit < 8u; bit++) {
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

size_t simforeign_picture_head(unsigned char *bytes, size_t cap, uint32_t width, uint32_t height) {
    if (bytes == NULL || cap < sizeof simforeign_head) {
        return 0u;
    }
    memcpy(bytes, simforeign_head, sizeof simforeign_head);
    simforeign_put_word(bytes + SIMFOREIGN_WIDTH_START, width);
    simforeign_put_word(bytes + SIMFOREIGN_HEIGHT_START, height);
    simforeign_put_word(bytes + SIMFOREIGN_CRC_PLACE, simforeign_crc(bytes + SIMFOREIGN_CRC_START, SIMFOREIGN_CRC_BYTES));
    return sizeof simforeign_head;
}
