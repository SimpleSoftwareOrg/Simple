#ifndef SYSTEMS_POSTING_EDITORIAL_FORM_SETUP_FORM_SETUP_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_FORM_SETUP_FORM_SETUP_WORDS_H

#include "lib/base/core/buf.h"
#include "systems/posting/shared/posting_route/posting_route.h"

void form_setup_words(core_buf_t *dest, const posting_route_form *form, const char lang[POSTING_ROUTE_LANG_BYTES]);
void form_setup_ahead_words(core_buf_t *dest, uint32_t fresh, uint32_t anew);

#endif
