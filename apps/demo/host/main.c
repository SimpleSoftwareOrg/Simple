#include "apps/demo/host/demo_rooms.h"
#include "lib/drv/rootload/rootload.h"

int main(int count, char **words) {
    const rootload_host host = {.program = "demo_host", .rooms = demo_rooms, .pages = demo_room_pages, .page_rooms = demo_page_rooms,
                                .own_folder_allowed = true, .local_allowed = true};
    return rootload_main(&host, count, words);
}
