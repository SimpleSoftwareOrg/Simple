#include "tools/whatships/whatships.h"

const whatships_mark whatships_mark_table[] = {
    {"apps/club/", RELCLASS_SIGN_IN | RELCLASS_RIGHTS | RELCLASS_PAYMENT | RELCLASS_OUTSIDE},
    {"apps/demo/", RELCLASS_OUTSIDE},
    {"apps/factory/", RELCLASS_SIGN_IN | RELCLASS_RIGHTS | RELCLASS_OUTSIDE},
    {"lib/base/", 0},
    {"lib/draw/", 0},
    {"lib/edge/", RELCLASS_SIGN_IN | RELCLASS_OUTSIDE},
    {"lib/edge/access", RELCLASS_SIGN_IN | RELCLASS_RIGHTS | RELCLASS_OUTSIDE},
    {"lib/fmt/claims", RELCLASS_SIGN_IN},
    {"lib/fmt/cred", RELCLASS_SIGN_IN},
    {"lib/fmt/credfile", RELCLASS_SIGN_IN},
    {"lib/fmt/euro", 0},
    {"lib/fmt/hmac", RELCLASS_SIGN_IN},
    {"lib/fmt/keybook", RELCLASS_SIGN_IN},
    {"lib/fmt/keyset", RELCLASS_SIGN_IN},
    {"lib/fmt/passkeydata", RELCLASS_SIGN_IN | RELCLASS_OUTSIDE},
    {"lib/fmt/personseal", RELCLASS_SIGN_IN},
    {"lib/fmt/sha256", RELCLASS_SIGN_IN},
    {"lib/io/es256", RELCLASS_SIGN_IN | RELCLASS_FOREIGN},
    {"lib/io/rs256", RELCLASS_SIGN_IN | RELCLASS_FOREIGN},
    {"lib/io/tls_stream", RELCLASS_OUTSIDE | RELCLASS_FOREIGN},
    {"lib/mod/keyring", RELCLASS_SIGN_IN | RELCLASS_RIGHTS},
    {"lib/mod/members", RELCLASS_RIGHTS},
    {"lib/mod/passkeys", RELCLASS_SIGN_IN},
    {"lib/mod/signin", RELCLASS_SIGN_IN},
    {"lib/mod/signin/catalog", RELCLASS_SIGN_IN},
    {"lib/rt/", 0},
    {"systems/demo_front/", RELCLASS_OUTSIDE},
    {"systems/demo_kiosk/", 0},
    {"systems/demo_tally/", 0},
    {"systems/money/", RELCLASS_PAYMENT},
    {"systems/outside/", RELCLASS_OUTSIDE},
    {"systems/outside/viva/", RELCLASS_PAYMENT | RELCLASS_OUTSIDE},
};
const uint32_t whatships_mark_count = sizeof whatships_mark_table / sizeof whatships_mark_table[0];

const whatships_limit whatships_limit_table[] = {
    {"club", 0},
    {"demo", 0},
    {"factory", 0},
};
const uint32_t whatships_limit_count = sizeof whatships_limit_table / sizeof whatships_limit_table[0];
