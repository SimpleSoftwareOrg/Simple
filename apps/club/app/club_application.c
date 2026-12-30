#include "apps/club/app/club_app.h"
#include "systems/front/system/front_system.h"
#include "systems/house/system/house_system.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/money/system/money_system.h"
#include "systems/outside/system/outside_system.h"
#include "systems/posting/system/posting_system.h"
#include "systems/screens/system/screens_system.h"
#include "systems/trade/system/trade_system.h"
#include "systems/venue/system/venue_system.h"

static const ev_system *const club_systems[CLUB_SYSTEMS] = {
    &venue_system, &money_system, &outside_system, &front_system,
#include "apps/club/app/club_trade_systems.h"
#include "apps/club/app/club_house_systems.h"
    &posting_system,
    &inbox_system,
    &screens_system,
};

const ev_application club_application = {
    .name = "club",
    .systems = club_systems,
    .system_count = CLUB_SYSTEMS,
    .routes = club_routes,
    .route_count = CLUB_ROUTES,
};
