#ifndef LIB_DRV_WEBHEAD_TESTS_WEBHEAD_SESSION_KIT_H
#define LIB_DRV_WEBHEAD_TESTS_WEBHEAD_SESSION_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/media/tests/mediakit.h"
#include "lib/drv/webhead/webhead.h"
#include "lib/edge/sessioncheck/sessioncheck.h"
#include "lib/mod/members/catalog/members_catalog.h"

enum {
    WEBHEAD_KIT_ANA_PERSON = 11,
    WEBHEAD_KIT_BORIS_PERSON = 12,
    WEBHEAD_KIT_ANA_SESSION = 21,
    WEBHEAD_KIT_BORIS_SESSION = 22,
    WEBHEAD_KIT_SEAL_VERSION = 3,
    WEBHEAD_KIT_HEAD_ROOM = 4096
};

extern const char webhead_kit_ana_signs[];
extern const char webhead_kit_boris_signs[];
extern const char webhead_kit_ana_cookie[];
extern const char webhead_kit_boris_cookie[];
extern const char webhead_kit_boris_email[];
extern const char webhead_kit_own_origin[];
extern const char webhead_kit_same_site[];
extern const int64_t webhead_kit_end_us;
extern const int64_t webhead_kit_kept_end_us;

typedef struct webhead_session_world {
    passkeys_sessions sessions;
    people_members members;
    sessioncheck_setup setup;
    webhead_sessions wire;
    webhead_site site;
    unsigned char scratch[EDGETOKEN_SCRATCH_BYTES];
    edgetoken_result_t result;
    char email[EDGETOKEN_EMAIL_BYTES];
    webhead_person person;
    uint32_t used_calls;
    uint32_t used_session;
    uint32_t address_calls;
    bool address_ok;
    const char *ana_address;
    size_t len_override;
    bool use_len_override;
    char viewer_buf[EDGETOKEN_CLIENT_ID_BYTES];
    core_str_t viewer;
} webhead_session_world;

__attribute__((warn_unused_result)) webhead_session_world *webhead_session_kit_fresh(void);

__attribute__((warn_unused_result)) webhead_signer webhead_session_kit_signer(webhead_session_world *world, int64_t now_utc, bool with_sessions);

void webhead_session_kit_prepare(webhead_session_world *world, size_t email_cap);

__attribute__((warn_unused_result)) uint16_t webhead_session_kit_ask(webhead_session_world *world, const webhead_fields *fields, const webhead_asked *asked,
                                                                     size_t email_cap);

__attribute__((warn_unused_result)) bool webhead_session_kit_viewer(webhead_session_world *world);

__attribute__((warn_unused_result)) bool webhead_session_kit_all_zero(const void *data, size_t len);

#endif
