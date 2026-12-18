#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/house/shared/house_access/tests/house_access_model.h"

static const uint8_t any_staff_actions[] = {1, 2, 12, 0};
static const uint8_t owner_untargeted_actions[] = {4, 17, 0};
static const uint8_t view_actions[] = {3, 19, 0};
static const uint8_t contribute_actions[] = {6, 7, 8, 20, 0};

static house_verdict say(uint8_t answer, uint8_t audit) {
    house_verdict verdict;
    verdict.answer = answer;
    verdict.audit = audit;
    return verdict;
}

static bool listed(const uint8_t *list, uint8_t action) {
    bool found = false;
    for (size_t index = 0; list[index] != 0; index++) found = found || list[index] == action;
    return found;
}

static bool usable(const house_caller *caller) {
    if (caller == NULL) return false;
    bool person_class = caller->caller_class == 1 && caller->person > 0;
    bool known_role = caller->role == 1 || caller->role == 2;
    return person_class && known_role && caller->active;
}

static bool owner(const house_caller *caller) {
    return caller->role == 2;
}

static int64_t grant_worth(house_grant grant, uint32_t person, int32_t today) {
    int64_t now = today;
    int64_t last = grant.end_day;
    if (grant.person != person) return 0;
    if (grant.ends && now > last) return 0;
    if (grant.level != 1 && grant.level != 2) return 0;
    return grant.level;
}

static int64_t model_level(const house_case_facts *facts, uint32_t person, int32_t today) {
    int64_t best = 0;
    if (facts == NULL || facts->erased || person == 0) return 0;
    uint64_t read = facts->grant_count < 16u ? facts->grant_count : 16u;
    for (uint64_t index = 0; index < read; index++) {
        int64_t worth = grant_worth(facts->grants[index], person, today);
        if (worth > best) best = worth;
    }
    return best;
}

static bool has_room(const house_case_facts *facts, uint32_t person) {
    uint64_t read = facts->grant_count < 16u ? facts->grant_count : 16u;
    bool present = false;
    for (uint64_t index = 0; index < read; index++) present = present || facts->grants[index].person == person;
    return present || read < 16u;
}

static house_verdict owner_case(const house_case_ask *ask) {
    bool known_level = ask->grant.level == 1 || ask->grant.level == 2;
    if (ask->action == 15 && (ask->grant.person == 0 || !known_level)) return say(2, 2);
    if (ask->action == 15 && !has_room(ask->target, ask->grant.person)) return say(4, 2);
    if (ask->action == 16 && ask->grant.person == 0) return say(2, 2);
    return say(1, 1);
}

static house_verdict model_on_case(const house_caller *caller, const house_case_ask *ask) {
    if (ask->target == NULL || ask->target->erased) return say(3, 3);
    if (owner(caller)) return owner_case(ask);
    int64_t level = model_level(ask->target, caller->person, ask->today);
    if (level == 0) return say(3, 2);
    if (listed(view_actions, ask->action)) return say(1, 1);
    if (listed(contribute_actions, ask->action) && level == 2) return say(1, 1);
    return say(2, 2);
}

static bool profile_linked(const house_profile_facts *profile, uint32_t person, int32_t today) {
    bool seen = false;
    if (profile->links == NULL) return false;
    uint64_t read = profile->link_count < 2048u ? profile->link_count : 2048u;
    for (uint64_t index = 0; index < read; index++) seen = seen || model_level(profile->links[index], person, today) > 0;
    return seen;
}

static house_verdict model_profile(const house_caller *caller, const house_case_ask *ask) {
    const house_profile_facts *profile = ask->profile;
    if (profile == NULL) return owner(caller) && ask->action == 14 ? say(1, 1) : say(3, 3);
    if (profile->erased) return say(3, 3);
    if (owner(caller)) return say(1, 1);
    if (!profile_linked(profile, caller->person, ask->today)) return say(3, 2);
    return ask->action == 13 ? say(1, 1) : say(2, 2);
}

static bool profile_action(const house_case_ask *ask) {
    if (ask->action == 18) return ask->profile != NULL;
    return ask->action == 13 || ask->action == 14;
}

static house_verdict model_known_action(const house_caller *caller, const house_case_ask *ask) {
    uint8_t action = ask->action;
    if (listed(any_staff_actions, action)) return say(1, 1);
    if (action == 10) return owner(caller) || caller->door ? say(1, 1) : say(2, 2);
    if (listed(owner_untargeted_actions, action)) return owner(caller) ? say(1, 1) : say(2, 2);
    if (profile_action(ask)) return model_profile(caller, ask);
    return model_on_case(caller, ask);
}

house_verdict house_access_model_case(const house_caller *caller, const house_case_ask *ask) {
    if (ask == NULL || !usable(caller)) return say(2, 2);
    if (ask->action < 1 || ask->action > 21) return say(2, 2);
    return model_known_action(caller, ask);
}

static house_verdict model_sees_case_media(const house_caller *caller, const house_case_facts *facts, int32_t today) {
    if (facts == NULL || facts->erased) return say(3, 3);
    if (owner(caller) || model_level(facts, caller->person, today) > 0) return say(1, 1);
    return say(3, 2);
}

static house_verdict model_sees(const house_caller *caller, const house_media_facts *media, int32_t today) {
    if (media == NULL) return say(3, 3);
    if (media->scope == 1 || media->scope == 4) return say(1, 1);
    if (media->scope == 2) return owner(caller) ? say(1, 1) : say(3, 2);
    if (media->scope != 3) return say(2, 2);
    return model_sees_case_media(caller, media->scope_case, today);
}

house_verdict house_access_model_media_get(const house_caller *caller, const house_media_ask *ask) {
    if (ask == NULL || !usable(caller)) return say(2, 2);
    return model_sees(caller, ask->media, ask->today);
}

static house_verdict model_into_case(const house_caller *caller, const house_media_ask *ask) {
    const house_case_facts *destination = ask->destination;
    if (destination == NULL || destination->erased) return say(3, 3);
    if (owner(caller)) return say(1, 1);
    int64_t level = model_level(destination, caller->person, ask->today);
    if (level == 0) return say(3, 2);
    if (level != 2 || ask->media->scope != 3 || ask->media->scope_case == NULL) return say(2, 2);
    return ask->media->scope_case->case_id == destination->case_id ? say(1, 1) : say(2, 2);
}

house_verdict house_access_model_media_attach(const house_caller *caller, const house_media_ask *ask) {
    if (ask == NULL || !usable(caller) || (ask->into != 1 && ask->into != 2)) return say(2, 2);
    house_verdict seen = model_sees(caller, ask->media, ask->today);
    if (seen.answer != 1) return seen;
    if (ask->into == 1) return model_into_case(caller, ask);
    if (ask->media->scope == 3 || ask->media->scope == 4) return say(2, 2);
    return owner(caller) ? say(1, 1) : say(2, 2);
}

static house_verdict model_article(const house_caller *caller, const house_knowhow_ask *ask) {
    if (ask->article == NULL) return say(3, 3);
    uint8_t access = ask->article->access;
    if (access != 1 && access != 2) return say(2, 2);
    if (owner(caller)) return say(1, 1);
    if (access == 2) return say(3, 2);
    return ask->action >= 3 && ask->action <= 5 ? say(1, 1) : say(2, 2);
}

static house_verdict model_create(const house_caller *caller, const house_article_facts *requested) {
    if (requested != NULL && requested->access != 1 && requested->access != 2) return say(2, 2);
    if (owner(caller)) return say(1, 1);
    return requested != NULL && requested->access == 1 ? say(1, 1) : say(2, 2);
}

house_verdict house_access_model_knowhow(const house_caller *caller, const house_knowhow_ask *ask) {
    if (ask == NULL || !usable(caller)) return say(2, 2);
    if (ask->action < 1 || ask->action > 13) return say(2, 2);
    if (ask->action == 1 || ask->action == 2) return say(1, 1);
    if (ask->action == 6) return model_create(caller, ask->article);
    return model_article(caller, ask);
}
