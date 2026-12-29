#include "apps/club/clubd/plan/clubd_page_plan.h"

#include <string.h>

#include "apps/club/face/face_posts_words.h"

static const char *plan_block_name(const pageblocks_block *block) {
    return block->bound == NULL ? "" : block->bound->part->drawn->name;
}

static bool plan_is_keys(const pageblocks_block *block) {
    const char *name = plan_block_name(block);
    return strcmp(name, "keys_wrong") == 0 || strcmp(name, "keys_fine") == 0 || strcmp(name, "keys_now") == 0;
}

static bool plan_closed_away(const pageblocks_block *block) {
    const char *name = plan_block_name(block);
    return strcmp(name, "posts_not_sent") == 0 || strcmp(name, "posts_planned") == 0;
}

static void plan_close(pageblocks_plan *plan, bool (*away)(const pageblocks_block *block)) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < plan->block_count; index++) {
        if (away(&plan->blocks[index])) continue;
        if (kept != index) plan->blocks[kept] = plan->blocks[index];
        kept++;
    }
    plan->block_count = kept;
}

void clubd_plan_without_keys(pageblocks_plan *plan) {
    plan_close(plan, plan_is_keys);
}

void clubd_plan_posts(pageblocks_plan *plan, bool reads_posts) {
    if (!reads_posts) plan_close(plan, plan_closed_away);
    for (uint32_t index = 0; index < plan->block_count; index++) {
        pageblocks_block *block = &plan->blocks[index];
        const pageblocks_words *posts = block->bound == NULL ? NULL : face_posts_words_of(block->bound->part->drawn->name, reads_posts);
        if (posts != NULL) block->words = posts;
        if (!reads_posts) block->counts = false;
    }
}
