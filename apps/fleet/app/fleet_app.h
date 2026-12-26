#ifndef APPS_FLEET_APP_FLEET_APP_H
#define APPS_FLEET_APP_FLEET_APP_H

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhost/evhost.h"

enum { FLEET_HEAD = 0 };

enum { FLEET_PLAN_KINDS = 14, FLEET_PLAN_REFS = 20, FLEET_PLAN_INSTANCES = 2 };

extern const ev_application fleet_application;
extern const evhost_config fleet_host;

#endif
