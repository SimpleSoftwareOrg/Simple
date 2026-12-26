#include "lib/fmt/landask/src/landask_internal.h"

#include <string.h>

static const char *const field_texts[LANDASK_FIELDS] = {
    [LANDASK_HOLDS] = "",
    [LANDASK_KEY] = "the build service answered another question",
    [LANDASK_ASKER] = "the question was not made for this landing",
    [LANDASK_TARGET_COUNT] = "the build service found another number of targets",
    [LANDASK_TARGETS] = "the build service found another list of targets",
    [LANDASK_CHECKS] = "the build service found another number of required checks",
    [LANDASK_GONE_COUNT] = "the build service found another number of targets that are gone",
    [LANDASK_GONE] = "the build service found another list of targets that are gone",
    [LANDASK_RULES] = "the build service found another digest of the rules",
    [LANDASK_JUDGE] = "the build service found another digest of the judge",
};

static const char *const refusal_texts[LANDASK_REFUSALS] = {
    [LANDASK_FINE] = "",
    [LANDASK_UNKNOWN_TREE] = "the tree is not in the table",
    [LANDASK_UNKNOWN_TREE_AHEAD] = "the tree ahead is not in the table",
    [LANDASK_UNKNOWN_TOOLS] = "the image and the build program are not in the table",
    [LANDASK_NOTHING_REQUIRED] = "nothing is required",
    [LANDASK_OTHER_TARGET] = "the named target is not the one of the question",
    [LANDASK_NO_LISTS_FOR_ONE] = "one check has no lists",
    [LANDASK_NOT_WRITTEN] = "the build question could not be written",
};

bool landask_same(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, BUILDASK_DIGEST_BYTES) == 0;
}

bool landask_is_set(const buildask_digest *digest) {
    static const uint8_t zeros[BUILDASK_DIGEST_BYTES];
    return memcmp(digest->bytes, zeros, sizeof zeros) != 0;
}

const char *landask_field_text(landask_field field) {
    return (uint32_t)field < LANDASK_FIELDS ? field_texts[field] : "";
}

const char *landask_refusal_text(landask_refusal refusal) {
    return (uint32_t)refusal < LANDASK_REFUSALS ? refusal_texts[refusal] : "";
}
