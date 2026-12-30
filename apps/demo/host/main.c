#include "apps/demo/host/demo_rooms.h"
#include "lib/drv/rootload/rootload.h"

int main(int count, char **words) {
    const rootload_host host = {.program = "demo_host", .room = &demo_rooms[0], .own_folder_allowed = true};
    return rootload_main(&host, count, words);
}
