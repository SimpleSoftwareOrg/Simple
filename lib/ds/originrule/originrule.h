#ifndef LIB_DS_ORIGINRULE_ORIGINRULE_H
#define LIB_DS_ORIGINRULE_ORIGINRULE_H

#include <stdint.h>

enum { ORIGINRULE_DIGEST_BYTES = 32 };

typedef enum { ORIGINRULE_OWNER = 1, ORIGINRULE_USER, ORIGINRULE_FACTORY, ORIGINRULE_FOREIGN } originrule_origin;

typedef enum { ORIGINRULE_LOGIN_PLAN = 1, ORIGINRULE_LOGIN_KEY = 2 } originrule_login;

typedef enum { ORIGINRULE_CONTENT_UNKNOWN = 0, ORIGINRULE_CONTENT_NONE, ORIGINRULE_CONTENT_PROTECTED } originrule_content;

typedef enum {
    ORIGINRULE_OUTSIDE_UNKNOWN = 0,
    ORIGINRULE_OUTSIDE_NONE,
    ORIGINRULE_OUTSIDE_CHECKED,
    ORIGINRULE_OUTSIDE_DIRECT
} originrule_outside;

typedef enum { ORIGINRULE_YES = 1, ORIGINRULE_NO_LOGIN, ORIGINRULE_ALL_THREE, ORIGINRULE_NEEDS_KEY } originrule_verdict;

typedef struct originrule_question {
    originrule_origin worst;
    originrule_login login;
    originrule_content content;
    originrule_outside outside;
} originrule_question;

typedef struct originrule_yes {
    originrule_origin person;
    uint8_t shown[ORIGINRULE_DIGEST_BYTES];
    uint8_t text[ORIGINRULE_DIGEST_BYTES];
} originrule_yes;

__attribute__((warn_unused_result)) originrule_origin originrule_worst(originrule_origin left, originrule_origin right);
__attribute__((warn_unused_result)) originrule_origin originrule_agreed(originrule_origin origin, const originrule_yes *yes);
__attribute__((warn_unused_result)) uint32_t originrule_logins(originrule_origin origin);
__attribute__((warn_unused_result)) originrule_verdict originrule_may(const originrule_question *question);

#endif
