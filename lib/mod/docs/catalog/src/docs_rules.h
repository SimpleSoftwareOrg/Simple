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

__attribute__((warn_unused_result)) bool docs_key_is_whole(const docs_item *item);
__attribute__((warn_unused_result)) bool docs_why_fits(uint8_t seal, uint16_t bytes);
__attribute__((warn_unused_result)) bool docs_source_fits(const docs_source *source);
__attribute__((warn_unused_result)) bool docs_moved_in_fits(uint8_t moved_in, uint8_t source_author, uint8_t origin);
__attribute__((warn_unused_result)) bool docs_folder_fits(ev_bytes folder);

__attribute__((warn_unused_result)) bool docs_text_wanted_fits(const docs_text_wanted *event);
__attribute__((warn_unused_result)) bool docs_text_taken_fits(const docs_text_taken *event);
__attribute__((warn_unused_result)) bool docs_paper_fits(const docs_paper_agreed *paper);
__attribute__((warn_unused_result)) bool docs_paper_waits_fits(const docs_paper_waits *event);
__attribute__((warn_unused_result)) bool docs_linked_fits(const docs_linked *event);
__attribute__((warn_unused_result)) bool docs_folders_landed_fits(const docs_folders_landed *event);

#endif
