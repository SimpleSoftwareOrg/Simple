#ifndef LIB_DS_OUTBOOK_SRC_OUTBOOK_INTERNAL_H
#define LIB_DS_OUTBOOK_SRC_OUTBOOK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/outbook/outbook.h"

enum { OUTBOOK_OWNED = 2 };

__attribute__((warn_unused_result)) outbook_row *outbook_row_at(const outbook *book, uint32_t link);
__attribute__((warn_unused_result)) uint32_t outbook_link_of(const outbook *book, const outbook_digest *digest);
void outbook_enter_bucket(outbook *book, uint32_t link);
void outbook_leave_bucket(outbook *book, uint32_t link);
__attribute__((warn_unused_result)) bool outbook_is_older(const outbook_row *left, const outbook_row *right);
void outbook_enter(outbook *book, uint32_t link);
void outbook_leave(outbook *book, uint32_t link);
__attribute__((warn_unused_result)) const outbook_row *outbook_head(const outbook *book, uint32_t queue);
void outbook_remove(outbook *book, uint32_t link);

#endif
