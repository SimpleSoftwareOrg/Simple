#include "systems/posting/editorial/posting_ask/tests/posting_ask_sheet_kit.h"

#include <stdio.h>
#include <string.h>

#include "systems/posting/editorial/posting_ask/posting_ask.h"

static posting_ask_facts sheet_kit_facts(const posting_ask_sheet_kit *kit) {
    return (posting_ask_facts){.posts = kit->state("editorial.posts"), .pubs = kit->state("editorial.publications"),
                               .drafting = kit->state("editorial.drafting"), .rules = kit->state("editorial.rules"),
                               .content = kit->state("posting.content"), .schedule = kit->state("editorial.schedule"),
                               .week_batch = kit->state("editorial.week_batch"), .follow = kit->state("editorial.pub_follow"),
                               .marks = kit->state("editorial.pub_marks"), .alerts = kit->state("editorial.posting_alerts")};
}

bool posting_ask_sheet_kit_hash(const posting_ask_sheet_kit *kit, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                uint8_t out[EDITORIAL_HASH_BYTES]) {
    static posting_ask_scratch room;
    const posting_ask_facts facts = sheet_kit_facts(kit);
    const posts_entry *entry = facts.posts == NULL ? NULL : posts_find(facts.posts, post_id);
    const posting_ask_outlook *after;
    memset(out, 0, EDITORIAL_HASH_BYTES);
    if (entry == NULL) return false;
    after = posting_ask_after_approve(&facts, &room, entry, kit->now_us);
    return approval_words_sheet_hash(&after->post, &room.gate.approval, out);
}

bool posting_ask_sheet_kit_hex(const posting_ask_sheet_kit *kit, const uint8_t post_id[EDITORIAL_ID_BYTES],
                               char out_hex[POSTING_ASK_SHEET_KIT_HEX]) {
    uint8_t hash[EDITORIAL_HASH_BYTES];
    const bool held = posting_ask_sheet_kit_hash(kit, post_id, hash);
    for (size_t index = 0; index < sizeof hash; index++) (void)snprintf(out_hex + index * 2u, 3, "%02x", hash[index]);
    return held;
}
