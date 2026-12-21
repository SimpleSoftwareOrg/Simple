#include <string.h>

#include "systems/posting/channels/instagram_answer/instagram_answer.h"

static bool answer_id_byte(unsigned char byte) {
    bool upper = byte >= 'A' && byte <= 'Z';
    bool lower = byte >= 'a' && byte <= 'z';
    bool digit = byte >= '0' && byte <= '9';
    return upper || lower || digit || byte == '_' || byte == '-';
}

bool instagram_container_id_valid(core_str_t value, size_t max_bytes) {
    const unsigned char *bytes = (const unsigned char *)value.ptr;
    if (value.ptr == NULL || value.len == 0 || value.len > max_bytes) return false;
    for (size_t pos = 0; pos < value.len; pos++) {
        if (!answer_id_byte(bytes[pos])) return false;
    }
    return true;
}

bool instagram_parse_iso_utc(core_str_t text, int64_t *utc_dest) {
    return posting_media_parse_iso_utc(text, utc_dest);
}

bool instagram_call_is_quota(const instagram_call_record *record) {
    static const char quota[] = "quota";
    if (record == NULL || record->operation != CHANNELS_OP_CHECK || record->step != CHANNELS_STEP_SINGLE) return false;
    if (record->ref_bytes != INSTAGRAM_QUOTA_REF_BYTES) return false;
    return memcmp(record->ref, quota, INSTAGRAM_QUOTA_REF_BYTES) == 0;
}
