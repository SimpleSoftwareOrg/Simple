#include "systems/house/shared/house_access/src/house_access_part.h"

enum case_target { TARGET_NONE = 0, TARGET_CASE = 1, TARGET_PROFILE = 2, TARGET_ERASE = 3 };

enum case_need { NEED_OWNER = 0, NEED_ANY_STAFF = 1, NEED_DOOR = 2, NEED_VIEW = 3, NEED_CONTRIBUTE = 4 };

typedef struct case_rule {
    uint8_t target;
    uint8_t need;
} case_rule;

static const case_rule case_rules[HOUSE_CASE_MEDIA_ORIGINAL + 1] = {
    [HOUSE_CASE_LIST] = {TARGET_NONE, NEED_ANY_STAFF},
    [HOUSE_CASE_SEARCH] = {TARGET_NONE, NEED_ANY_STAFF},
    [HOUSE_CASE_GET] = {TARGET_CASE, NEED_VIEW},
    [HOUSE_CASE_CREATE] = {TARGET_NONE, NEED_OWNER},
    [HOUSE_CASE_UPDATE] = {TARGET_CASE, NEED_OWNER},
    [HOUSE_CASE_ADD_ENTRY] = {TARGET_CASE, NEED_CONTRIBUTE},
    [HOUSE_CASE_ADD_ACTION] = {TARGET_CASE, NEED_CONTRIBUTE},
    [HOUSE_CASE_COMPLETE_ACTION] = {TARGET_CASE, NEED_CONTRIBUTE},
    [HOUSE_CASE_SET_OUTCOME] = {TARGET_CASE, NEED_OWNER},
    [HOUSE_CASE_BANS] = {TARGET_NONE, NEED_DOOR},
    [HOUSE_CASE_EXPORT] = {TARGET_CASE, NEED_OWNER},
    [HOUSE_CASE_PEOPLE] = {TARGET_NONE, NEED_ANY_STAFF},
    [HOUSE_CASE_PERSON] = {TARGET_PROFILE, NEED_VIEW},
    [HOUSE_CASE_SET_PERSON] = {TARGET_PROFILE, NEED_OWNER},
    [HOUSE_CASE_GRANT] = {TARGET_CASE, NEED_OWNER},
    [HOUSE_CASE_REVOKE] = {TARGET_CASE, NEED_OWNER},
    [HOUSE_CASE_AUDIT] = {TARGET_NONE, NEED_OWNER},
    [HOUSE_CASE_ERASE] = {TARGET_ERASE, NEED_OWNER},
    [HOUSE_CASE_MEDIA_GET] = {TARGET_CASE, NEED_VIEW},
    [HOUSE_CASE_MEDIA_ATTACH] = {TARGET_CASE, NEED_CONTRIBUTE},
    [HOUSE_CASE_MEDIA_ORIGINAL] = {TARGET_CASE, NEED_OWNER},
};

static house_verdict untargeted(const house_caller *caller, uint8_t need) {
    if (house_access_is_owner(caller) || need == NEED_ANY_STAFF) return house_access_allowed();
    if (need == NEED_DOOR && caller->door) return house_access_allowed();
    return house_access_refused();
}

static house_verdict by_level(uint32_t level, uint8_t need) {
    if (level == 0) return house_access_verdict(HOUSE_NOT_FOUND, HOUSE_REFUSED);
    if (need == NEED_VIEW) return house_access_allowed();
    if (need == NEED_CONTRIBUTE && level >= HOUSE_GRANT_CONTRIBUTE) return house_access_allowed();
    return house_access_refused();
}

static bool grant_valid(const house_grant *grant) {
    if (grant->person == 0) return false;
    return grant->level == HOUSE_GRANT_VIEW || grant->level == HOUSE_GRANT_CONTRIBUTE;
}

static house_verdict owner_on_case(const house_case_ask *ask) {
    if (ask->action == HOUSE_CASE_REVOKE && ask->grant.person == 0) return house_access_refused();
    if (ask->action != HOUSE_CASE_GRANT) return house_access_allowed();
    if (!grant_valid(&ask->grant)) return house_access_refused();
    if (house_access_grant_slot(ask->target, ask->grant.person) >= HOUSE_GRANTS_MAX) {
        return house_access_verdict(HOUSE_FULL, HOUSE_REFUSED);
    }
    return house_access_allowed();
}

static house_verdict on_case(const house_caller *caller, const house_case_ask *ask, uint8_t need) {
    if (ask->target == NULL || ask->target->erased) return house_access_verdict(HOUSE_NOT_FOUND, HOUSE_NOT_FOUND);
    if (house_access_is_owner(caller)) return owner_on_case(ask);
    return by_level(house_access_grant_level(ask->target, caller->person, ask->today), need);
}

static bool profile_seen(const house_profile_facts *profile, uint32_t person, int32_t today) {
    if (profile->links == NULL) return false;
    uint32_t count = profile->link_count;
    if (count > HOUSE_PROFILE_LINKS_MAX) count = HOUSE_PROFILE_LINKS_MAX;
    for (uint32_t index = 0; index < count; index++) {
        if (house_access_grant_level(profile->links[index], person, today) > 0) return true;
    }
    return false;
}

static house_verdict on_profile(const house_caller *caller, const house_case_ask *ask, uint8_t need) {
    const house_profile_facts *profile = ask->profile;
    bool owner = house_access_is_owner(caller);
    if (profile == NULL && owner && ask->action == HOUSE_CASE_SET_PERSON) return house_access_allowed();
    if (profile == NULL || profile->erased) return house_access_verdict(HOUSE_NOT_FOUND, HOUSE_NOT_FOUND);
    if (owner) return house_access_allowed();
    if (!profile_seen(profile, caller->person, ask->today)) return house_access_verdict(HOUSE_NOT_FOUND, HOUSE_REFUSED);
    if (need == NEED_VIEW) return house_access_allowed();
    return house_access_refused();
}

house_verdict house_access_case(const house_caller *caller, const house_case_ask *ask) {
    if (ask == NULL || !house_access_admitted(caller)) return house_access_refused();
    if (ask->action == 0 || ask->action > HOUSE_CASE_MEDIA_ORIGINAL) return house_access_refused();
    case_rule rule = case_rules[ask->action];
    if (rule.target == TARGET_NONE) return untargeted(caller, rule.need);
    if (rule.target == TARGET_PROFILE) return on_profile(caller, ask, rule.need);
    if (rule.target == TARGET_ERASE && ask->profile != NULL) return on_profile(caller, ask, rule.need);
    return on_case(caller, ask, rule.need);
}
