#include "systems/house/shared/house_access/src/house_access_part.h"

enum knowhow_rule { RULE_STAFF_READS = 1, RULE_STAFF_READS_ARTICLE = 2, RULE_STAFF_CREATES = 3, RULE_OWNERS_WRITE_ARTICLE = 4 };

static const uint8_t knowhow_rules[HOUSE_KNOWHOW_REQUIRE + 1] = {
    [HOUSE_KNOWHOW_LIST] = RULE_STAFF_READS,
    [HOUSE_KNOWHOW_SEARCH] = RULE_STAFF_READS,
    [HOUSE_KNOWHOW_GET] = RULE_STAFF_READS_ARTICLE,
    [HOUSE_KNOWHOW_HISTORY] = RULE_STAFF_READS_ARTICLE,
    [HOUSE_KNOWHOW_READ] = RULE_STAFF_READS_ARTICLE,
    [HOUSE_KNOWHOW_CREATE] = RULE_STAFF_CREATES,
    [HOUSE_KNOWHOW_UPDATE] = RULE_OWNERS_WRITE_ARTICLE,
    [HOUSE_KNOWHOW_ATTACH] = RULE_OWNERS_WRITE_ARTICLE,
    [HOUSE_KNOWHOW_LINK] = RULE_OWNERS_WRITE_ARTICLE,
    [HOUSE_KNOWHOW_ARCHIVE] = RULE_OWNERS_WRITE_ARTICLE,
    [HOUSE_KNOWHOW_RESTORE] = RULE_OWNERS_WRITE_ARTICLE,
    [HOUSE_KNOWHOW_CHECK] = RULE_OWNERS_WRITE_ARTICLE,
    [HOUSE_KNOWHOW_REQUIRE] = RULE_OWNERS_WRITE_ARTICLE,
};

static bool known_access(const house_article_facts *article) {
    return article->access == HOUSE_ARTICLE_STAFF || article->access == HOUSE_ARTICLE_OWNERS;
}

static house_verdict on_create(const house_caller *caller, const house_article_facts *requested) {
    if (requested != NULL && !known_access(requested)) return house_access_refused();
    if (house_access_is_owner(caller)) return house_access_allowed();
    if (requested == NULL || requested->access != HOUSE_ARTICLE_STAFF) return house_access_refused();
    return house_access_allowed();
}

static house_verdict on_article(const house_caller *caller, const house_article_facts *article, uint8_t rule) {
    if (article == NULL) return house_access_verdict(HOUSE_NOT_FOUND, HOUSE_NOT_FOUND);
    if (!known_access(article)) return house_access_refused();
    if (house_access_is_owner(caller)) return house_access_allowed();
    if (article->access == HOUSE_ARTICLE_OWNERS) return house_access_verdict(HOUSE_NOT_FOUND, HOUSE_REFUSED);
    return rule == RULE_STAFF_READS_ARTICLE ? house_access_allowed() : house_access_refused();
}

house_verdict house_access_knowhow(const house_caller *caller, const house_knowhow_ask *ask) {
    if (ask == NULL || !house_access_admitted(caller)) return house_access_refused();
    if (ask->action == 0 || ask->action > HOUSE_KNOWHOW_REQUIRE) return house_access_refused();
    uint8_t rule = knowhow_rules[ask->action];
    if (rule == RULE_STAFF_READS) return house_access_allowed();
    if (rule == RULE_STAFF_CREATES) return on_create(caller, ask->article);
    return on_article(caller, ask->article, rule);
}

bool house_access_knowhow_opens(const house_caller *caller) {
    house_knowhow_ask ask = {.article = NULL, .action = HOUSE_KNOWHOW_LIST};
    return house_access_knowhow(caller, &ask).answer == HOUSE_ALLOWED;
}
