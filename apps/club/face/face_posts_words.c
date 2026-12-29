#include "apps/club/face/face_posts_words.h"

#include <string.h>

enum { POSTS_WORDS_BLOCKS = 5 };

typedef struct posts_words_row {
    const char *block;
    pageblocks_words reads[1];
    pageblocks_words closed[1];
} posts_words_row;

static const char posts_words_role[] = "You may not read the posts yet. To read them, tell Claude: \"Give me the role of a reader in posting.\"";

static const pageblocks_words posts_words_keys[1] = {
    {.name = "The card about the keys for posting", .area = "the posts", .calm = "Nothing about the keys now."}};

static const posts_words_row posts_words_rows[POSTS_WORDS_BLOCKS] = {
    {.block = "posts_waiting",
     .reads = {{.name = "The waiting posts", .area = "the posts", .calm = "No post waits.", .one = "post", .many = "posts"}},
     .closed = {{.name = "The waiting posts", .area = "the posts", .calm = posts_words_role, .one = "post", .many = "posts"}}},
    {.block = "posts_planned",
     .reads = {{.name = "The planned posts", .area = "the posts", .calm = "No post is planned.", .one = "post", .many = "posts"}},
     .closed = {{.name = "The planned posts", .area = "the posts", .calm = "This list opens with the same role.", .one = "post", .many = "posts"}}},
    {.block = "posts_not_sent",
     .reads = {{.name = "The posts that were not sent", .area = "the posts", .calm = "No post is left unsent.", .one = "post", .many = "posts"}},
     .closed = {{.name = "The posts that were not sent", .area = "the posts", .calm = "These posts open with the same role.", .one = "post", .many = "posts"}}},
    {.block = "post",
     .reads = {{.name = "This post", .area = "the posts", .calm = "This post is not here."}},
     .closed = {{.name = "This post", .area = "the posts", .calm = posts_words_role}}},
    {.block = "post_approval",
     .reads = {{.name = "The approval", .area = "the posts", .calm = "Not known who approved this."}},
     .closed = {{.name = "The approval", .area = "the posts", .calm = posts_words_role}}},
};

const pageblocks_words *face_posts_words_of(const char *block, bool reads_posts) {
    for (uint32_t index = 0; index < POSTS_WORDS_BLOCKS; index++) {
        const posts_words_row *row = &posts_words_rows[index];
        if (strcmp(row->block, block) == 0) return reads_posts ? row->reads : row->closed;
    }
    return strncmp(block, "keys_", strlen("keys_")) == 0 ? posts_words_keys : NULL;
}
