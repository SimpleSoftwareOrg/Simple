#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/editorial_inputs/editorial_forms.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void forms_check_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void forms_check_fuzz_form(const uint8_t *data, size_t size) {
    editorial_route_form_set form = {.route_id = 1, .channel = 1};
    size_t bound = size < sizeof form ? size : sizeof form;
    if (bound > 0) memcpy(&form, data, bound);
    if (!editorial_route_form_valid(&form)) return;
    forms_check_fuzz_require(form.route_id >= 1 && form.route_id <= 64);
    forms_check_fuzz_require(form.channel >= 1 && form.channel <= 16);
    forms_check_fuzz_require(form.image_max <= 4 && form.variant_count <= 4 && form.text_max_chars <= 8192);
    forms_check_fuzz_require(form.enabled == 1 || (form.parts == 0 && form.variants[0] == 0));
}

static bool forms_check_fuzz_ends(const char *prefix, size_t bound) {
    const char *star = memchr(prefix, '*', bound);
    if (prefix[bound - 1] == '/') return true;
    if (star == NULL || star == prefix || star[-1] != '/') return false;
    bound -= (size_t)(star - prefix);
    return (bound == 5 && memcmp(star, "*.jpg", 5) == 0) || (bound == 6 && memcmp(star, "*.jpeg", 6) == 0);
}

static void forms_check_fuzz_prefix(const uint8_t *data, size_t size) {
    char prefix[192];
    size_t bound = size < sizeof prefix ? size : sizeof prefix;
    if (bound == 0) return;
    memcpy(prefix, data, bound);
    if (!editorial_image_prefix_valid(prefix, bound)) {
        forms_check_fuzz_require(!editorial_image_prefix_settable(prefix, bound));
        return;
    }
    forms_check_fuzz_require(bound <= 160 && prefix[0] != '/' && forms_check_fuzz_ends(prefix, bound));
    forms_check_fuzz_require(editorial_image_prefix_settable(prefix, bound) ==
                             (memchr(prefix, '*', bound) == NULL || prefix[bound - 1] != '/'));
    forms_check_fuzz_require(memchr(prefix, '?', bound) == NULL && memchr(prefix, '#', bound) == NULL);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    forms_check_fuzz_form(data, size);
    forms_check_fuzz_prefix(data, size);
    return 0;
}
