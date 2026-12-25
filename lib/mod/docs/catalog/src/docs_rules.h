#ifndef LIB_MOD_DOCS_CATALOG_SRC_DOCS_RULES_H
#define LIB_MOD_DOCS_CATALOG_SRC_DOCS_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/docs/catalog/docs_read.h"

typedef struct docs_source {
    const uint8_t *digest;
    uint16_t part;
    uint16_t parts;
} docs_source;

bool docs_key_is_whole(const docs_item *item);
bool docs_why_fits(uint8_t seal, uint16_t bytes);
bool docs_source_fits(const docs_source *source);
bool docs_moved_in_fits(uint8_t moved_in, uint8_t source_author, uint8_t origin);
bool docs_folder_fits(ev_bytes folder);

bool docs_text_wanted_fits(const docs_text_wanted *event);
bool docs_text_taken_fits(const docs_text_taken *event);
bool docs_paper_fits(const docs_paper_agreed *paper);
bool docs_paper_waits_fits(const docs_paper_waits *event);
bool docs_linked_fits(const docs_linked *event);
bool docs_folders_landed_fits(const docs_folders_landed *event);

#endif
