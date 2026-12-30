#include "lib/drv/rootapp/rootapp.h"

#include <stddef.h>
#include <string.h>

#include "lib/drv/rootapp/src/rootapp_internal.h"
#include "lib/drv/rootknown/rootknown.h"

static bool is_of_this_boundary(const rootapp_export *exported) {
    static const uint32_t text[ROOTAPP_TEXTS] = {ROOTAPP_TEXT_0, ROOTAPP_TEXT_1, ROOTAPP_TEXT_2, ROOTAPP_TEXT_3};
    return exported->contract == ROOTAPP_CONTRACT && memcmp(exported->text, text, sizeof text) == 0 && exported->shape == ROOTAPP_SHAPE;
}

static const char *refusal_of(const rootapp_export *exported, bool local_allowed) {
    const root_config *config;
    if (exported == NULL) return "the application is missing";
    if (!is_of_this_boundary(exported)) return "the application was built for another version of the program";
    config = exported->config;
    if (config == NULL || config->host == NULL) return "the application is not whole";
    if (config->drivers != NULL || config->driver_count != 0) return "the application brings drivers of its own";
    if (config->local_access && !local_allowed) return "the application wants a local sign-in, and this program does not allow one";
    return NULL;
}

static const char PAGE_ROOM[] = "the page of the application needs more room than this program has";

static bool page_seated(rootapp *application, const root_club_page *page, const rootapp_host *host) {
    if (page == NULL) return true;
    if (!root_club_page_seat(&application->page, page, host->page_room, host->page_room_bytes)) return false;
    if (page->switched == NULL) return true;
    application->page.switched = &application->switched;
    return root_club_page_seat(&application->switched, page->switched, host->page_room, host->page_room_bytes);
}

static const char CONTEXT[] = "the application names a state that is none of its systems";

static rootapp_state config_taken(rootapp *application, const root_config *config, const char *digits) {
    application->foreign = config;
    application->config = *config;
    application->config.host = &application->seat.hosting;
    application->config.application = digits;
    if (config->club_page != NULL) application->config.club_page = &application->page;
    if (rootapp_contexts(application)) return ROOTAPP_GOING;
    application->foreign = NULL;
    return rootapp_say(application, CONTEXT);
}

rootapp_state rootapp_begin(rootapp *application, const rootapp_export *exported, const rootapp_host *host) {
    evseat_args args = {.known = &root_known_system};
    const char *refusal;
    if (application == NULL) return ROOTAPP_REFUSED;
    memset(application, 0, sizeof *application);
    if (host == NULL) return rootapp_say(application, "the program gives the application no room");
    refusal = refusal_of(exported, host->local_allowed);
    if (refusal != NULL) return rootapp_say(application, refusal);
    if (!page_seated(application, exported->config->club_page, host)) return rootapp_say(application, PAGE_ROOM);
    args.room = host->room;
    args.foreign = exported->config->host;
    if (evseat_begin(&application->seat, &args, &application->report) != EVSEAT_OK) return rootapp_say_seat(application);
    return config_taken(application, exported->config, host->digits);
}

rootapp_state rootapp_turn(rootapp *application) {
    if (application == NULL || application->foreign == NULL) return ROOTAPP_REFUSED;
    if (evseat_turn(&application->seat, &application->report) != EVSEAT_OK) {
        application->foreign = NULL;
        return rootapp_say_seat(application);
    }
    if (!application->seat.done) return ROOTAPP_GOING;
    application->foreign = NULL;
    return ROOTAPP_READY;
}
