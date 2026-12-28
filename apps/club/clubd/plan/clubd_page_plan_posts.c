#include "apps/club/clubd/plan/clubd_page_plan.h"

#include <string.h>

#include "apps/club/face/face_posts_words.h"

static bool plan_closed_away(const pageblocks_block *block) {
    const char *name = block->bound == NULL ? "" : block->bound->part->drawn->name;
    return strcmp(name, "posts_not_sent") == 0 || strcmp(name, "posts_planned") == 0;
}

static void plan_close_posts(pageblocks_plan *plan) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < plan->block_count; index++) {
        if (plan_closed_away(&plan->blocks[index])) continue;
        if (kept != index) plan->blocks[kept] = plan->blocks[index];
        kept++;
    }
    plan->block_count = kept;
}

void clubd_plan_posts(pageblocks_plan *plan, bool reads_posts) {
    if (!reads_posts) plan_close_posts(plan);
    for (uint32_t index = 0; index < plan->block_count; index++) {
        pageblocks_block *block = &plan->blocks[index];
        const pageblocks_words *posts = block->bound == NULL ? NULL : face_posts_words_of(block->bound->part->drawn->name, reads_posts);
        if (posts != NULL) block->words = posts;
        if (!reads_posts) block->counts = false;
    }
}
