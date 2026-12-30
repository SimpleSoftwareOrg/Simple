#include <stdint.h>
#include <string.h>

#include "lib/rt/evsaved/tests/evsaved_kit.h"
#include "lib/sim/testfit/testfit.h"

enum { BITS = 8, FRAME = 160, HEAD = 128, ENTRY = 72, END = 32 };

static const uint32_t POLYNOMIAL = 0x82F63B78u;
static evsaved_kit_verdict judge_verdict;

uint64_t evsaved_kit_number(const unsigned char *bytes, uint32_t width) {
    uint64_t value = 0;
    for (uint32_t index = width; index > 0u; index--) value = (value << BITS) | bytes[index - 1u];
    return value;
}

uint32_t evsaved_kit_sum(const unsigned char *bytes, uint32_t count) {
    uint32_t sum = UINT32_MAX;
    for (uint32_t index = 0; index < count; index++) {
        sum ^= bytes[index];
        for (uint32_t bit = 0; bit < BITS; bit++) sum = (sum >> 1) ^ ((sum & 1u) != 0u ? POLYNOMIAL : 0u);
    }
    return ~sum;
}

static bool judge_zeros(const unsigned char *bytes, uint32_t count) {
    uint32_t others = 0;
    for (uint32_t index = 0; index < count; index++) others += bytes[index] != 0u;
    return others == 0u;
}

static bool judge_head(const unsigned char *head, const unsigned char *key) {
    bool form = memcmp(head, "evsaved1", 8) == 0 && evsaved_kit_number(head + 8, 4) == 1u && evsaved_kit_number(head + 12, 4) == 128u;
    bool sizes = evsaved_kit_number(head + 36, 4) <= 512u && judge_zeros(head + 80, 44);
    return form && sizes && memcmp(head + 48, key, 32) == 0 && evsaved_kit_number(head + 124, 4) == evsaved_kit_sum(head, 124);
}

static bool judge_end(const unsigned char *head, const unsigned char *end, uint32_t count) {
    bool form = memcmp(end, "evsaved.", 8) == 0 && evsaved_kit_number(end + 8, 8) == count;
    bool copies = memcmp(end + 16, head + 36, 4) == 0 && memcmp(end + 20, head + 124, 4) == 0;
    return form && copies && judge_zeros(end + 24, 4) && evsaved_kit_number(end + 28, 4) == evsaved_kit_sum(end, 28);
}

static uint32_t judge_part(const unsigned char *part, uint32_t room, uint32_t index) {
    uint64_t length;
    uint32_t body;
    const unsigned char *zero;
    if (room < ENTRY) return 0;
    length = evsaved_kit_number(part + 48, 8);
    zero = memchr(part, 0, 48);
    if (length > room - ENTRY || zero == NULL || zero == part) return 0;
    body = 64u + ((length & UINT32_MAX) + 7u) / 8u * 8u;
    if (body > room - 8u || evsaved_kit_number(part + 56, 8) != index) return 0;
    if (!judge_zeros(zero, 48u - ((zero - part) & 63u))) return 0;
    if (evsaved_kit_number(part + body, 8) != evsaved_kit_sum(part, body)) return 0;
    judge_verdict.found[index] = (evsaved_input){{(const char *)part, (zero - part) & 63u}, part + 64, length & UINT32_MAX};
    return body + 8u;
}

static bool judge_parts(const unsigned char *image, uint32_t count) {
    uint32_t place = HEAD;
    for (uint32_t index = 0; index < judge_verdict.parts; index++) {
        uint32_t size = judge_part(image + place, count - END - place, index);
        if (size == 0u) return false;
        place += size;
    }
    return place == count - END;
}

const evsaved_kit_verdict *evsaved_kit_judge(uint32_t count, const unsigned char *key) {
    const unsigned char *image = evsaved_kit_image();
    memset(&judge_verdict, 0, sizeof judge_verdict);
    if (count < FRAME || !judge_head(image, key) || !judge_end(image, image + count - END, count)) return &judge_verdict;
    judge_verdict.group = evsaved_kit_number(image + 24, 8);
    judge_verdict.parts = testfit_u32(evsaved_kit_number(image + 36, 4));
    judge_verdict.usable = judge_parts(image, count);
    return &judge_verdict;
}
