#ifndef HOUSE_ACCESS_H
#define HOUSE_ACCESS_H

#include <stdbool.h>
#include <stdint.h>

enum house_caller_class { HOUSE_CALLER_PERSON = 1, HOUSE_CALLER_SERVICE_READER = 2, HOUSE_CALLER_LOG_MODE = 3 };

enum house_role { HOUSE_ROLE_NONE = 0, HOUSE_ROLE_STAFF = 1, HOUSE_ROLE_OWNER = 2 };

enum house_answer { HOUSE_ALLOWED = 1, HOUSE_REFUSED = 2, HOUSE_NOT_FOUND = 3, HOUSE_FULL = 4 };

enum house_case_action {
    HOUSE_CASE_LIST = 1,
    HOUSE_CASE_SEARCH = 2,
    HOUSE_CASE_GET = 3,
    HOUSE_CASE_CREATE = 4,
    HOUSE_CASE_UPDATE = 5,
    HOUSE_CASE_ADD_ENTRY = 6,
    HOUSE_CASE_ADD_ACTION = 7,
    HOUSE_CASE_COMPLETE_ACTION = 8,
    HOUSE_CASE_SET_OUTCOME = 9,
    HOUSE_CASE_BANS = 10,
    HOUSE_CASE_EXPORT = 11,
    HOUSE_CASE_PEOPLE = 12,
    HOUSE_CASE_PERSON = 13,
    HOUSE_CASE_SET_PERSON = 14,
    HOUSE_CASE_GRANT = 15,
    HOUSE_CASE_REVOKE = 16,
    HOUSE_CASE_AUDIT = 17,
    HOUSE_CASE_ERASE = 18,
    HOUSE_CASE_MEDIA_GET = 19,
    HOUSE_CASE_MEDIA_ATTACH = 20,
    HOUSE_CASE_MEDIA_ORIGINAL = 21
};

enum house_grant_level { HOUSE_GRANT_VIEW = 1, HOUSE_GRANT_CONTRIBUTE = 2 };

enum house_media_scope { HOUSE_MEDIA_STAFF = 1, HOUSE_MEDIA_OWNERS = 2, HOUSE_MEDIA_CASE = 3, HOUSE_MEDIA_DOOR = 4 };

enum house_media_into { HOUSE_INTO_CASE = 1, HOUSE_INTO_KNOWHOW = 2 };

enum house_article_access { HOUSE_ARTICLE_STAFF = 1, HOUSE_ARTICLE_OWNERS = 2 };

enum house_knowhow_action {
    HOUSE_KNOWHOW_LIST = 1,
    HOUSE_KNOWHOW_SEARCH = 2,
    HOUSE_KNOWHOW_GET = 3,
    HOUSE_KNOWHOW_HISTORY = 4,
    HOUSE_KNOWHOW_READ = 5,
    HOUSE_KNOWHOW_CREATE = 6,
    HOUSE_KNOWHOW_UPDATE = 7,
    HOUSE_KNOWHOW_ATTACH = 8,
    HOUSE_KNOWHOW_LINK = 9,
    HOUSE_KNOWHOW_ARCHIVE = 10,
    HOUSE_KNOWHOW_RESTORE = 11,
    HOUSE_KNOWHOW_CHECK = 12,
    HOUSE_KNOWHOW_REQUIRE = 13
};

enum house_access_limits { HOUSE_GRANTS_MAX = 16, HOUSE_PROFILE_LINKS_MAX = 2048 };

typedef struct house_caller {
    uint32_t person;
    uint8_t caller_class;
    uint8_t role;
    bool active;
    bool door;
} house_caller;

typedef struct house_grant {
    uint32_t person;
    int32_t end_day;
    uint8_t level;
    bool ends;
} house_grant;

typedef struct house_case_facts {
    uint32_t case_id;
    uint32_t grant_count;
    bool erased;
    house_grant grants[HOUSE_GRANTS_MAX];
} house_case_facts;

typedef struct house_profile_facts {
    const house_case_facts *const *links;
    uint32_t link_count;
    bool erased;
} house_profile_facts;

typedef struct house_media_facts {
    const house_case_facts *scope_case;
    uint8_t scope;
} house_media_facts;

typedef struct house_article_facts {
    uint8_t access;
} house_article_facts;

typedef struct house_case_ask {
    const house_case_facts *target;
    const house_profile_facts *profile;
    house_grant grant;
    int32_t today;
    uint8_t action;
} house_case_ask;

typedef struct house_media_ask {
    const house_media_facts *media;
    const house_case_facts *destination;
    int32_t today;
    uint8_t into;
} house_media_ask;

typedef struct house_knowhow_ask {
    const house_article_facts *article;
    uint8_t action;
} house_knowhow_ask;

typedef struct house_verdict {
    uint8_t answer;
    uint8_t audit;
} house_verdict;

__attribute__((warn_unused_result)) house_verdict house_access_case(const house_caller *caller, const house_case_ask *ask);
__attribute__((warn_unused_result)) house_verdict house_access_media_get(const house_caller *caller, const house_media_ask *ask);
__attribute__((warn_unused_result)) house_verdict house_access_media_attach(const house_caller *caller, const house_media_ask *ask);
__attribute__((warn_unused_result)) house_verdict house_access_knowhow(const house_caller *caller, const house_knowhow_ask *ask);
__attribute__((warn_unused_result)) bool house_access_knowhow_opens(const house_caller *caller);
__attribute__((warn_unused_result)) uint32_t house_access_grant_level(const house_case_facts *target, uint32_t person, int32_t today);
__attribute__((warn_unused_result)) uint32_t house_access_grant_slot(const house_case_facts *target, uint32_t person);

#endif
