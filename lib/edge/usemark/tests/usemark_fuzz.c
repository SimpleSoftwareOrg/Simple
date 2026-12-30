#include <stdlib.h>
#include <string.h>

#include "lib/edge/usemark/tests/usemark_kit.h"

enum { CLASS_PLACE = 1, ROLE_PLACE = 2, SORT_PLACE = 3, MARK_PLACE = 12, BYTE_BITS = 8 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void any_text(const uint8_t *data, size_t size) {
    usemark_fields fields;
    usemark_answer answer = usemark_open(usemark_kit_key, (core_str_t){(const char *)data, size}, &fields);
    require(answer == USEMARK_OK || usemark_kit_all_bytes(&fields, sizeof fields, 0));
    require(answer != USEMARK_OK || size == USEMARK_TICKET_SIGNS);
    require(answer != USEMARK_NO_KEY && answer != USEMARK_NOT_ON);
}

static bool good_fields(const uint8_t *bytes) {
    bool known_class = bytes[CLASS_PLACE] == USEMARK_STAFF || bytes[CLASS_PLACE] == USEMARK_GUEST;
    bool unmarked = usemark_kit_all_bytes(bytes + MARK_PLACE, USEMARK_MARK_BYTES, 0);
    bool known_sort = bytes[SORT_PLACE] == USEMARK_USE || (bytes[SORT_PLACE] == USEMARK_TAPS && unmarked);
    return bytes[0] == USEMARK_VERSION && known_class && known_sort;
}

static void sealed_bytes(usemark_kit_paper *paper) {
    usemark_fields fields;
    usemark_answer answer;
    require(usemark_kit_seal(usemark_kit_key, paper));
    answer = usemark_kit_read(usemark_kit_key, paper, &fields);
    require(answer == (good_fields(paper->bytes) ? USEMARK_OK : USEMARK_BAD_FIELD));
    if (answer != USEMARK_OK) return;
    require(fields.person_class == paper->bytes[CLASS_PLACE]);
    require(fields.role == paper->bytes[ROLE_PLACE]);
    require(memcmp(fields.mark, paper->bytes + MARK_PLACE, sizeof fields.mark) == 0);
}

static void one_bit_turned(usemark_kit_paper *paper, uint32_t bit) {
    usemark_fields fields;
    paper->bytes[bit / BYTE_BITS] ^= (1u << (bit % BYTE_BITS)) & UINT8_MAX;
    usemark_kit_write(paper);
    require(usemark_kit_read(usemark_kit_key, paper, &fields) == USEMARK_BAD_SEAL);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    usemark_kit_paper paper = {0};
    any_text(data, size);
    if (size <= USEMARK_KIT_SEALED_BYTES) return 0;
    memcpy(paper.bytes, data, USEMARK_KIT_SEALED_BYTES);
    sealed_bytes(&paper);
    paper.bytes[0] = USEMARK_VERSION;
    paper.bytes[CLASS_PLACE] = USEMARK_STAFF + paper.bytes[CLASS_PLACE] % 2u;
    paper.bytes[SORT_PLACE] = USEMARK_USE;
    sealed_bytes(&paper);
    one_bit_turned(&paper, data[USEMARK_KIT_SEALED_BYTES] % (USEMARK_TICKET_BYTES * BYTE_BITS));
    return 0;
}
