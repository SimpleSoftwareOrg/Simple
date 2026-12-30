#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum { YES_PAUSE_ARGS = 256, YES_PAUSE_WORDS = 512 };

static char yes_pause_said[YES_PAUSE_WORDS];
static char yes_pause_shown[YES_PAUSE_WORDS];
static char yes_pause_args[YES_PAUSE_ARGS];

static void yes_pause_keep(char kept[YES_PAUSE_WORDS], const char *lead) {
    const char *found = strstr(approval_kit_reply(), lead);
    size_t length;
    kept[0] = '\0';
    if (found == NULL) return;
    found += strlen(lead);
    length = strcspn(found, "\n");
    if (length >= YES_PAUSE_WORDS) length = YES_PAUSE_WORDS - 1u;
    memcpy(kept, found, length);
    kept[length] = '\0';
    if (length > 0u && kept[length - 1u] == '.') kept[length - 1u] = '\0';
}

static void yes_pause_approve(ctest_t *test, const char *post_hex) {
    const char *hash;
    (void)snprintf(yes_pause_args, sizeof yes_pause_args, "{\"post_id\":\"%s\"}", post_hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SHOW, yes_pause_args));
    hash = strstr(approval_kit_reply(), "content_hash: ");
    CHECK(test, hash != NULL);
    if (hash == NULL) return;
    (void)snprintf(yes_pause_args, sizeof yes_pause_args, "{\"post_id\":\"%s\",\"content_hash\":\"%.64s\"}", post_hex, hash + 14);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_APPROVE, yes_pause_args));
}

static void yes_pause_play(ctest_t *test, const char *story, bool is_paused) {
    char post_hex[WALK_HEX];
    CHECK(test, walk_play(test, story));
    walk_name_post(post_hex);
    yes_pause_approve(test, post_hex);
    yes_pause_keep(yes_pause_said, "; as things stand, ");
    (void)snprintf(yes_pause_args, sizeof yes_pause_args, "{\"post_id\":\"%s\"}", post_hex);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SHOW, yes_pause_args));
    yes_pause_keep(yes_pause_shown, "\nas things stand: ");
    if (strcmp(yes_pause_said, yes_pause_shown) != 0 || (strstr(yes_pause_said, "asked for a pause until") != NULL) != is_paused) {
        printf("story %s\n  said  %s\n  shown %s\n", story, yes_pause_said, yes_pause_shown);
    }
    CHECK_EQ_STR(test, yes_pause_said, yes_pause_shown);
    CHECK(test, (strstr(yes_pause_said, "asked for a pause until") != NULL) == is_paused);
}

static void t_a_corrections_yes_names_the_pause(ctest_t *test) {
    yes_pause_play(test, "lea^e", true);
    yes_pause_play(test, "nlea^e", true);
}

static void t_no_pause_none_named(ctest_t *test) {
    yes_pause_play(test, "le", false);
    yes_pause_play(test, "nle", false);
}

CTEST_SUITE("posting_yes_pause",
            {"a_corrections_yes_names_the_pause", t_a_corrections_yes_names_the_pause},
            {"no_pause_none_named", t_no_pause_none_named})
