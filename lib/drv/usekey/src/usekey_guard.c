#include <errno.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/drv/usekey/usekey.h"

extern int32_t lstat(const char *path, struct stat *found);

enum { MODE_OF_OTHERS = 0077, MODE_KIND = 0170000, MODE_SOCK = 0140000, PEER_OF_LINUX = 17 };

typedef struct guard_peer {
    int32_t process;
    uint32_t user;
    uint32_t group;
} guard_peer;

static usekey_place look(void *context, const char *place) {
    struct stat found;
    (void)context;
    if (lstat(place, &found) != 0) return errno == ENOENT ? USEKEY_PLACE_MISSING : USEKEY_PLACE_OPEN;
    if ((found.st_mode & MODE_KIND) != MODE_SOCK || found.st_uid != geteuid()) return USEKEY_PLACE_OPEN;
    return (found.st_mode & MODE_OF_OTHERS) == 0 ? USEKEY_PLACE_GOOD : USEKEY_PLACE_OPEN;
}

static bool is_ours(void *context, int32_t descriptor) {
    guard_peer peer = {0};
    socklen_t length = sizeof peer;
    (void)context;
    if (getsockopt(descriptor, SOL_SOCKET, PEER_OF_LINUX, &peer, &length) != 0) return false;
    return length == sizeof peer && peer.user == geteuid();
}

const usekey_guard usekey_guard_real = {look, is_ours, NULL};
