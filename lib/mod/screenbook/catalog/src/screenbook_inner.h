#ifndef LIB_MOD_SCREENBOOK_CATALOG_SRC_SCREENBOOK_INNER_H
#define LIB_MOD_SCREENBOOK_CATALOG_SRC_SCREENBOOK_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/screenbook/catalog/screenbook_book.h"

typedef struct screenbook_sizes {
    uint32_t name;
    uint32_t reason;
    uint32_t text;
    uint32_t kind;
} screenbook_sizes;

typedef struct screenbook_parts {
    core_str_t name;
    core_str_t reason;
    core_str_t text;
} screenbook_parts;

__attribute__((warn_unused_result)) uint32_t screenbook_documents_in(const screenbook_book *book);
__attribute__((warn_unused_result)) uint32_t screenbook_place_of(const screenbook_book *book, const screenbook_name *name);
__attribute__((warn_unused_result)) uint32_t screenbook_version_place(const screenbook_book *book, uint32_t number);
__attribute__((warn_unused_result)) bool screenbook_is_of(const screenbook_version *version, const screenbook_name *name);
__attribute__((warn_unused_result)) screenbook_name screenbook_name_of(const screenbook_document *document);
__attribute__((warn_unused_result)) screenbook_name screenbook_name_of_version(const screenbook_version *version);
__attribute__((warn_unused_result)) bool screenbook_split(ev_bytes tail, const screenbook_sizes *sizes, screenbook_parts *parts);

void screenbook_clear(screenbook_book *book, uint32_t place);
__attribute__((warn_unused_result)) uint32_t screenbook_free_place(const screenbook_book *book);
__attribute__((warn_unused_result)) bool screenbook_kept_has_room(const screenbook_book *book, uint32_t place, uint32_t text_bytes);
__attribute__((warn_unused_result)) core_str_t screenbook_text_of(const screenbook_book *book, const screenbook_version *version);
__attribute__((warn_unused_result)) screenbook_document *screenbook_open_document(screenbook_book *book, const screenbook_name *name);

#endif
