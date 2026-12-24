#include <stddef.h>

#include "lib/mod/consentbook/consentgiven/consentgiven.h"

static const ev_selector consentgiven_selectors[] = {
    {.name = "consentbook.settings", .offset = offsetof(consentgiven_state, settings), .bytes = sizeof(consentbook_settings)},
};

const ev_module consentgiven_module = {
    .name = "consentbook.given",
    .selectors = consentgiven_selectors,
    .selector_count = sizeof consentgiven_selectors / sizeof consentgiven_selectors[0],
    .state_bytes = sizeof(consentgiven_state),
};
