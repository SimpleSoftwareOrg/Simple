#ifndef SYSTEMS_FACTORY_FRONT_SYSTEM_FACTORY_FRONT_TABLE_H
#define SYSTEMS_FACTORY_FRONT_SYSTEM_FACTORY_FRONT_TABLE_H

#include "lib/view/declare/declare.h"

enum { FACTORY_FRONT_FAMILIES = 1, FACTORY_FRONT_ACTIONS = 11, FACTORY_FRONT_ENDPOINTS = 1 };

extern const declare_server factory_front_server;
extern const declare_family factory_front_families[];
extern const declare_action factory_front_actions[];
extern const declare_endpoint factory_front_endpoints[];
extern const declare_table factory_front_table;

#endif
