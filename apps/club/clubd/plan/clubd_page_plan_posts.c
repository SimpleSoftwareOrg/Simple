#include "apps/club/clubd/plan/clubd_page_plan.h"

#include <string.h>

#include "apps/club/face/face_posts_words.h"

static const char *plan_block_name(const pageblocks_block *block) {
    return block->bound == NULL ? "" : block->bound->part->drawn->name;
}

static bool plan_closed_away(const pageblocks_block *block) {
    const char *name = plan_block_name(block);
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

static bool plan_keys_silent(const pageblocks_block *block, const bool *says) {
    static const char *const names[] = {"keys_wrong", "keys_fine", "keys_now"};
    const char *name = plan_block_name(block);
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (strcmp(name, names[index]) == 0) return !says[index];
    }
    return false;
}

void clubd_plan_keys(pageblocks_plan *plan, const bool *says) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < plan->block_count; index++) {
        if (plan_keys_silent(&plan->blocks[index], says)) continue;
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
