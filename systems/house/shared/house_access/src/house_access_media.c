#include "systems/house/shared/house_access/src/house_access_part.h"

static house_verdict hidden(void) {
    return house_access_verdict(HOUSE_NOT_FOUND, HOUSE_REFUSED);
}

static house_verdict case_media(const house_caller *caller, const house_case_facts *scope_case, int32_t today) {
    if (scope_case == NULL || scope_case->erased) return house_access_verdict(HOUSE_NOT_FOUND, HOUSE_NOT_FOUND);
    if (house_access_is_owner(caller)) return house_access_allowed();
    if (house_access_grant_level(scope_case, caller->person, today) > 0) return house_access_allowed();
    return hidden();
}

static house_verdict media_seen(const house_caller *caller, const house_media_ask *ask) {
    const house_media_facts *media = ask->media;
    if (media == NULL) return house_access_verdict(HOUSE_NOT_FOUND, HOUSE_NOT_FOUND);
    switch (media->scope) {
    case HOUSE_MEDIA_STAFF:
    case HOUSE_MEDIA_DOOR:
        return house_access_allowed();
    case HOUSE_MEDIA_OWNERS:
        return house_access_is_owner(caller) ? house_access_allowed() : hidden();
    case HOUSE_MEDIA_CASE:
        return case_media(caller, media->scope_case, ask->today);
    default:
        return house_access_refused();
    }
}

static house_verdict into_knowhow(const house_caller *caller, const house_media_facts *media) {
    if (media->scope == HOUSE_MEDIA_CASE || media->scope == HOUSE_MEDIA_DOOR) return house_access_refused();
    return house_access_is_owner(caller) ? house_access_allowed() : house_access_refused();
}

static bool same_case(const house_media_facts *media, const house_case_facts *destination) {
    if (media->scope != HOUSE_MEDIA_CASE || media->scope_case == NULL) return false;
    return media->scope_case->case_id == destination->case_id;
}

static house_verdict into_case(const house_caller *caller, const house_media_ask *ask) {
    house_case_ask attach = {.target = ask->destination, .today = ask->today, .action = HOUSE_CASE_MEDIA_ATTACH};
    house_verdict verdict = house_access_case(caller, &attach);
    if (verdict.answer != HOUSE_ALLOWED || house_access_is_owner(caller)) return verdict;
    return same_case(ask->media, ask->destination) ? house_access_allowed() : house_access_refused();
}

house_verdict house_access_media_get(const house_caller *caller, const house_media_ask *ask) {
    if (ask == NULL || !house_access_admitted(caller)) return house_access_refused();
    return media_seen(caller, ask);
}

house_verdict house_access_media_attach(const house_caller *caller, const house_media_ask *ask) {
    if (ask == NULL || !house_access_admitted(caller)) return house_access_refused();
    if (ask->into != HOUSE_INTO_CASE && ask->into != HOUSE_INTO_KNOWHOW) return house_access_refused();
    house_verdict verdict = media_seen(caller, ask);
    if (verdict.answer != HOUSE_ALLOWED) return verdict;
    if (ask->into == HOUSE_INTO_KNOWHOW) return into_knowhow(caller, ask->media);
    return into_case(caller, ask);
}
