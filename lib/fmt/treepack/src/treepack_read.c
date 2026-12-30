#include <string.h>

#include "lib/fmt/treepack/src/treepack_internal.h"

enum {
    MODE_PLACE = 0,
    SHARED_PLACE,
    REST_PLACE,
    ROW_HEAD,
    FILE_BYTES = 40
};

const unsigned char treepack_mark[TREEPACK_MARK_BYTES] = {'t', 'r', 'e', 'e', 'p', 'a', 'c', 'k', TREEPACK_VERSION};

static bool all_zero(const char *bytes, size_t length) {
    for (size_t index = 0; index < length; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static bool take(core_str_t *rest, void *into, size_t length) {
    if (rest->len < length) return false;
    if (length != 0) memcpy(into, rest->ptr, length);
    rest->ptr += length;
    rest->len -= length;
    return true;
}

static treepack_fault short_head_fault(core_str_t bytes) {
    size_t check = bytes.len < sizeof treepack_mark ? bytes.len : sizeof treepack_mark;
    if (check != 0 && memcmp(bytes.ptr, treepack_mark, check) != 0) return TREEPACK_UNKNOWN_FORM;
    return TREEPACK_CUT_OFF;
}

treepack_fault treepack_head_read(core_str_t bytes, treepack_head *head) {
    uint8_t form_byte;
    memset(head, 0, sizeof *head);
    if (bytes.len < TREEPACK_HEAD_BYTES) return short_head_fault(bytes);
    if (memcmp(bytes.ptr, treepack_mark, sizeof treepack_mark) != 0) return TREEPACK_UNKNOWN_FORM;
    form_byte = (unsigned char)bytes.ptr[sizeof treepack_mark];
    if (form_byte != TREEPACK_WHOLE && form_byte != TREEPACK_DIFFERENCE) return TREEPACK_UNKNOWN_FORM;
    if (form_byte == TREEPACK_WHOLE && !all_zero(bytes.ptr + TREEPACK_BASE_AT, TREEROWS_DIGEST_BYTES)) {
        return TREEPACK_UNKNOWN_FORM;
    }
    memcpy(head->result, bytes.ptr + TREEPACK_RESULT_AT, TREEROWS_DIGEST_BYTES);
    memcpy(head->base, bytes.ptr + TREEPACK_BASE_AT, TREEROWS_DIGEST_BYTES);
    head->form = form_byte == TREEPACK_WHOLE ? TREEPACK_WHOLE : TREEPACK_DIFFERENCE;
    return TREEPACK_FINE;
}

static bool joins(const treepack_walk *walk, const uint8_t head[ROW_HEAD]) {
    size_t shared = head[SHARED_PLACE];
    if (head[MODE_PLACE] > TREEROWS_REPOSITORY || shared > walk->length ||
        shared + head[REST_PLACE] > TREEROWS_PATH_MOST) {
        return false;
    }
    return shared == walk->length || (unsigned char)walk->rest.ptr[0] > (unsigned char)walk->last[shared];
}

static bool take_path(treepack_walk *walk, const uint8_t head[ROW_HEAD]) {
    size_t shared = head[SHARED_PLACE];
    size_t rest_length = head[REST_PLACE];
    if (!take(&walk->rest, walk->last + shared, rest_length)) return false;
    walk->length = shared + rest_length;
    return true;
}

static bool take_file(treepack_walk *walk, uint8_t mode) {
    uint8_t raw[TREEPACK_SIZE_BYTES];
    uint64_t size = 0;
    memset(&walk->row, 0, sizeof walk->row);
    walk->row.mode = mode;
    if (mode == TREEROWS_GONE) return true;
    if (!take(&walk->rest, raw, sizeof raw)) return false;
    for (uint32_t index = 0; index < TREEPACK_SIZE_BYTES; index++) {
        size |= (uint64_t)raw[index] << (index * TREEPACK_BYTE_BITS);
    }
    walk->row.size = size;
    return take(&walk->rest, walk->row.content, TREEROWS_DIGEST_BYTES);
}

treepack_fault treepack_next(treepack_walk *walk) {
    uint8_t head[ROW_HEAD];
    size_t need;
    if (!take(&walk->rest, head, sizeof head)) return TREEPACK_CUT_OFF;
    walk->ended = head[REST_PLACE] == 0;
    if (walk->ended) return head[MODE_PLACE] == 0 && head[SHARED_PLACE] == 0 ? TREEPACK_FINE : TREEPACK_BAD_ROW;
    need = head[REST_PLACE] + (head[MODE_PLACE] == TREEROWS_GONE ? 0u : FILE_BYTES);
    if (walk->rest.len < need) return TREEPACK_CUT_OFF;
    if (!joins(walk, head)) return TREEPACK_BAD_ROW;
    return take_path(walk, head) && take_file(walk, head[MODE_PLACE]) ? TREEPACK_FINE : TREEPACK_CUT_OFF;
}
