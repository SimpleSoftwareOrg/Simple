#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_LENGTH_POSTING_LENGTH_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_LENGTH_POSTING_LENGTH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { POSTING_LENGTH_SERVICE_TELEGRAM = 1 };

typedef struct posting_length {
    uint64_t units;
    uint32_t limit;
    uint32_t bare_limit;
} posting_length;

__attribute__((warn_unused_result)) bool posting_length_units(uint8_t service, core_str_t text, uint64_t *units);
__attribute__((warn_unused_result)) posting_length posting_length_limits(const editorial_channel_desc *desc, bool pictured);
__attribute__((warn_unused_result)) bool posting_length_fits(const editorial_channel_desc *desc, core_str_t text, bool pictured, posting_length *out);
__attribute__((warn_unused_result)) bool posting_length_caption_over(const posting_content_state *content, const editorial_post_drafted *draft,
                                                                     const char *text, posting_view_buf *words);

#endif
