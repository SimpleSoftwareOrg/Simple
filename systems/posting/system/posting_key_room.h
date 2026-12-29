#ifndef SYSTEMS_POSTING_SYSTEM_POSTING_KEY_ROOM_H
#define SYSTEMS_POSTING_SYSTEM_POSTING_KEY_ROOM_H

#include "systems/posting/shared/keys_look/keys_look.h"

struct posting_key_room {
    keys_look_room screen;
    keys_look_key keys[KEYS_LOOK_KEYS];
};

#endif
