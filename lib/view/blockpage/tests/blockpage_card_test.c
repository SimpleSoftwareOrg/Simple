#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { CARD_DOCUMENT_BYTES = 16384, CARD_FILLERS = 23, CARD_MORE_MOST = 8, CARD_LETTERS = 112, CARD_FEWER = 88, CARD_STEP = 64, CARD_PART_BYTES = 2048 };

static char card_document[CARD_DOCUMENT_BYTES];
static char card_longer[CARD_DOCUMENT_BYTES];

static core_str_t card_str(const char *words) {
    return core_str_from_cstr(words);
}

static bool card_is(const blockpage_kit *kit, const char *name, const char *key, const char *word) {
    return core_str_eq(blockpage_kit_setting(kit, name, key), card_str(word));
}

static blockpage_kit *card_kit(uint32_t blocks, uint32_t cards) {
    blockpage_kit *kit = blockpage_kit_begin(blocks);
    for (uint32_t index = 0; index < blocks; index++) kit->blocks[index].card = (cards >> index & 1) == 1;
    return kit;
}

static void t_a_block_that_is_a_card_holds_everything_of_it(ctest_t *test) {
    blockpage_kit *kit = card_kit(1, 1);
    kit->blocks[0].foot = card_str("One more is a draft");
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, card_is(kit, "_b1", "component", "Card") && card_is(kit, "_b1", "child", "_b1__in"));
    CHECK(test, card_is(kit, "_b1__in", "component", "Column"));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b1__in"), "_b1__title _b1__state b1__root _b1__foot");
}

static void t_a_quiet_card_stands_only_over_what_it_has_to_show(ctest_t *test) {
    blockpage_kit *kit = card_kit(1, 1);
    kit->blocks[0].quiet = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, card_is(kit, "_b1", "component", "Column") && card_is(kit, "_b1__body", "component", "Card"));
    CHECK(test, card_is(kit, "_b1__body", "child", "_b1__in"));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b1__in"), "_b1__title _b1__state b1__root");
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/_seen")), 1);
    kit->rows.state = SCREENFRAME_NONE;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/_seen")), 0);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "Nothing now: Coming nights.");
}

static void t_a_line_of_a_card_is_a_card(ctest_t *test) {
    for (uint32_t way = 0; way < 2; way++) {
        blockpage_kit *kit = card_kit(1, 1);
        kit->blocks[0].folded = way == 0;
        kit->blocks[0].line = card_str("2 of 4 done");
        if (way == 1) kit->documents[0] = "no document";
        CHECK(test, blockpage_kit_write(kit));
        CHECK(test, card_is(kit, "_b1", "component", "Card") && card_is(kit, "_b1", "child", "_b1__in"));
        CHECK(test, card_is(kit, "_b1__in", "align", "start"));
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b1__in"), "_b1__line");
    }
}

static void t_a_denied_card_is_a_card(ctest_t *test) {
    blockpage_kit *kit = card_kit(1, 1);
    kit->denied = 1;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, card_is(kit, "_b1", "component", "Card") && card_is(kit, "_b1", "child", "_b1__in"));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b1__in"), "_b1__title _b1__state");
}

static void t_a_line_stands_only_between_two_plain_blocks(ctest_t *test) {
    for (uint32_t cards = 0; cards < 4; cards++) {
        blockpage_kit *kit = card_kit(2, cards);
        CHECK(test, blockpage_kit_write(kit));
        CHECK(test, (blockpage_kit_part(kit, "_b2__rule") != NULL) == (cards == 0));
        CHECK(test, strstr(blockpage_kit_children(kit, cards >= 2 ? "_b2__in" : "_b2"), "_b2__rule") == NULL || cards == 0);
    }
}

static void t_behind_a_quiet_block_no_line_is_said_for_a_card(ctest_t *test) {
    blockpage_kit *kit = card_kit(2, 2);
    kit->blocks[0].quiet = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, blockpage_kit_at(kit, "b2/_rule") == NULL && blockpage_kit_part(kit, "_b2__ruled") == NULL);
    kit = card_kit(2, 1);
    kit->blocks[0].quiet = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, blockpage_kit_at(kit, "b2/_rule") == NULL && blockpage_kit_part(kit, "_b2__ruled") == NULL);
}

static const char *card_stamp(uint32_t count) {
    blockpage_kit *kit = card_kit(2, 3);
    kit->blocks[1].quiet = true;
    kit->count = count;
    if (count == 0) kit->rows.state = SCREENFRAME_NONE;
    return blockpage_kit_write(kit) ? blockpage_kit_stamp() : "no page";
}

static void t_the_stamp_of_cards_does_not_follow_the_rows(ctest_t *test) {
    const char *stamp = card_stamp(5);
    CHECK_EQ_STR(test, card_stamp(0), stamp);
}

static void card_filled(char *into, uint32_t letters, uint32_t more) {
    static char parts[CARD_DOCUMENT_BYTES];
    const char *words = screendoc_kit_repeated("w", letters);
    const char *longer = screendoc_kit_repeated("w", letters + more);
    size_t used = (size_t)snprintf(parts, sizeof parts, "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"");
    for (uint32_t index = 0; index < CARD_FILLERS; index++) used += (size_t)snprintf(parts + used, CARD_PART_BYTES, ",\"t%u\"", index);
    used += (size_t)snprintf(parts + used, sizeof parts - used,
                             "]},{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},"
                             "{\"id\":\"night\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}");
    for (uint32_t index = 0; index < CARD_FILLERS; index++) {
        used += (size_t)snprintf(parts + used, CARD_PART_BYTES,
                                 ",{\"id\":\"t%u\",\"component\":\"Text\",\"variant\":\"caption\",\"juiTone\":\"quiet\",\"weight\":1,\"text\":\"%s\"}", index,
                                 index == 0 ? longer : words);
    }
    const char *made = screendoc_kit_small("\"nights\":{\"read\":\"diary.upcoming\"}", parts);
    memcpy(into, made, strlen(made) + 1);
}

static bool card_folds(uint32_t cards, uint32_t *folds) {
    blockpage_kit *kit = card_kit(BLOCKPAGE_BLOCKS, cards);
    for (uint32_t index = 0; index < BLOCKPAGE_BLOCKS; index++) kit->documents[index] = index == 0 ? card_longer : card_document;
    bool written = blockpage_kit_write(kit);
    *folds = kit->folds;
    return written;
}

static void t_a_block_that_just_fits_folds_as_a_card_and_the_page_stands(ctest_t *test) {
    bool found = false;
    card_filled(card_document, CARD_LETTERS, 0);
    for (uint32_t more = 0; more <= CARD_MORE_MOST && !found; more++) {
        uint32_t plain = 0;
        uint32_t cards = 0;
        card_filled(card_longer, CARD_FEWER, more * CARD_STEP);
        CHECK(test, card_folds(0, &plain));
        CHECK(test, card_folds((1U << BLOCKPAGE_BLOCKS) - 1, &cards));
        found = plain == 0 && cards > 0;
    }
    CHECK(test, found);
}

CTEST_SUITE("blockpage_card", {"a_block_that_is_a_card_holds_everything_of_it", t_a_block_that_is_a_card_holds_everything_of_it},
            {"a_quiet_card_stands_only_over_what_it_has_to_show", t_a_quiet_card_stands_only_over_what_it_has_to_show},
            {"a_line_of_a_card_is_a_card", t_a_line_of_a_card_is_a_card},
            {"a_denied_card_is_a_card", t_a_denied_card_is_a_card},
            {"a_line_stands_only_between_two_plain_blocks", t_a_line_stands_only_between_two_plain_blocks},
            {"behind_a_quiet_block_no_line_is_said_for_a_card", t_behind_a_quiet_block_no_line_is_said_for_a_card},
            {"the_stamp_of_cards_does_not_follow_the_rows", t_the_stamp_of_cards_does_not_follow_the_rows},
            {"a_block_that_just_fits_folds_as_a_card_and_the_page_stands", t_a_block_that_just_fits_folds_as_a_card_and_the_page_stands})
