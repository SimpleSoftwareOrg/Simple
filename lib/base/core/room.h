/* lib/base/core/room.h: the size of an array the caller names, for CORE_BUF_START and CORE_ARENA_START.
 * A pointer, an array of another kind or an array without a byte does not compile. */
#ifndef CORE_ROOM_H
#define CORE_ROOM_H

#define CORE_ROOM_IS_ARRAY(kind, room) (_Generic(&(room), kind(*)[sizeof(room)] : sizeof(room) > 0, default : 0))
#define CORE_ROOM_SIZE(kind, room) (sizeof(struct { _Static_assert(CORE_ROOM_IS_ARRAY(kind, room), "no array with room in it"); char bytes[sizeof(room)]; }))

#endif
