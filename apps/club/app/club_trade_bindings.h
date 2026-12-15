#ifndef APPS_CLUB_APP_CLUB_TRADE_BINDINGS_H
#define APPS_CLUB_APP_CLUB_TRADE_BINDINGS_H

    {.system = CLUB_TRADE, .kind = MIX_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_TRADE, .kind = MIX_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_TRADE, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_TRADE, .kind = RECIPES_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_TRADE, .kind = RECIPES_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_TRADE, .kind = SUPPLY_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = CLUB_TRADE, .kind = SUPPLY_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},

#endif
