#include <stdbool.h>
#include <string.h>

#include "lib/edge/usemark/usemark.h"

static const uint8_t no_reference[USEMARK_REFERENCE_BYTES];

static bool legal_check_named(const usemark_line *line) {
    if (line->checked_day == 0 || line->checked_day > USEMARK_DAY_LAST) return false;
    return memcmp(line->reference, no_reference, sizeof no_reference) != 0;
}

usemark_switch usemark_switch_of(const usemark_settings *settings, uint8_t person_class) {
    const usemark_line *line = person_class == USEMARK_STAFF ? &settings->staff : &settings->guest;
    if (person_class != USEMARK_STAFF && person_class != USEMARK_GUEST) return (usemark_switch){USEMARK_OFF, USEMARK_UNKNOWN_CLASS};
    if (line->word > USEMARK_ON) return (usemark_switch){USEMARK_OFF, USEMARK_UNKNOWN_WORD};
    if (person_class == USEMARK_GUEST && line->word != USEMARK_OFF && !legal_check_named(line)) {
        return (usemark_switch){USEMARK_OFF, USEMARK_NO_LEGAL_CHECK};
    }
    return (usemark_switch){line->word, USEMARK_AS_SET};
}
