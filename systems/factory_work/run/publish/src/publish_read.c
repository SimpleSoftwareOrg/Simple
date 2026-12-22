#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/clone/clone.h"
#include "systems/factory_work/run/publish/publish.h"

enum { PUBLISH_DECIMAL = 10 };

static const char publish_ref_start[] = "\trefs/heads/";
static const char publish_newline[] = "\n";

static bool take(const unsigned char **bytes, size_t *len, const char *want) {
    size_t size = strlen(want);
    if (*len < size || memcmp(*bytes, want, size) != 0) return false;
    *bytes += size;
    *len -= size;
    return true;
}

bool publish_read_ref(const unsigned char *bytes, size_t len, const char *name, char *head) {
    const unsigned char *rest = bytes;
    size_t left = len;
    if (len <= PUBLISH_HEAD_HEX || !clone_hex_ok((const char *)bytes, PUBLISH_HEAD_HEX)) return false;
    rest += PUBLISH_HEAD_HEX;
    left -= PUBLISH_HEAD_HEX;
    if (!take(&rest, &left, publish_ref_start) || !take(&rest, &left, publish_branch_prefix)) return false;
    if (!take(&rest, &left, name) || !take(&rest, &left, publish_newline) || left != 0u) return false;
    memcpy(head, bytes, PUBLISH_HEAD_HEX);
    return true;
}

bool publish_read_head(const unsigned char *bytes, size_t len, char *head) {
    if (len != PUBLISH_HEAD_HEX + 1u || bytes[PUBLISH_HEAD_HEX] != '\n') return false;
    if (!clone_hex_ok((const char *)bytes, PUBLISH_HEAD_HEX)) return false;
    memcpy(head, bytes, PUBLISH_HEAD_HEX);
    return true;
}

bool publish_read_number(const unsigned char *bytes, size_t len, uint32_t *number) {
    size_t digits = len > 0u && bytes[len - 1u] == '\n' ? len - 1u : len;
    uint32_t value = 0;
    if (digits == 0u || digits > PUBLISH_NUMBER_DIGITS || (digits > 1u && bytes[0] == '0')) return false;
    for (size_t index = 0; index < digits; index++) {
        if (bytes[index] < '0' || bytes[index] > '9') return false;
        value = value * PUBLISH_DECIMAL + (uint32_t)(bytes[index] - '0');
    }
    *number = value;
    return true;
}
