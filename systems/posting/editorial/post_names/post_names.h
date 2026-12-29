#ifndef SYSTEMS_POSTING_EDITORIAL_POST_NAMES_POST_NAMES_H
#define SYSTEMS_POSTING_EDITORIAL_POST_NAMES_POST_NAMES_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/drafting_book/drafting_book.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { POST_NAMES_LIST_MAX = 10 };

typedef struct post_names_tables {
    const posting_content_state *content;
    const drafting_state *drafting;
} post_names_tables;

typedef struct post_names_list {
    posting_view_buf buf;
    uint32_t count;
    uint8_t reserved[4];
} post_names_list;

__attribute__((warn_unused_result)) core_str_t post_names_title(const posting_content_state *content, const posts_entry *entry);
void post_names_put_title(posting_view_buf *buf, const posting_content_state *content, const posts_entry *entry);
__attribute__((warn_unused_result)) core_str_t post_names_channel(const drafting_state *drafting, uint8_t channel);

__attribute__((warn_unused_result)) post_names_list post_names_list_open(char *room, size_t bytes, const char *text);
void post_names_list_add(post_names_list *list, const char *lead, const post_names_tables *tables, const posts_entry *entry);
__attribute__((warn_unused_result)) const char *post_names_list_end(post_names_list *list);

#endif
