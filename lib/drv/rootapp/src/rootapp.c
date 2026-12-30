#include "lib/drv/rootapp/rootapp.h"

#include <stddef.h>
#include <string.h>

#include "lib/drv/rootapp/src/rootapp_internal.h"
#include "lib/drv/rootknown/rootknown.h"

static const char *refusal_of(const rootapp_export *exported) {
    const root_config *config;
    if (exported == NULL) return "the application is missing";
    if (exported->contract != ROOTAPP_CONTRACT || exported->shape != ROOTAPP_SHAPE) {
        return "the application was built for another version of the program";
    }
    config = exported->config;
    if (config == NULL || config->host == NULL) return "the application is not whole";
    if (config->drivers != NULL || config->driver_count != 0) return "the application brings drivers of its own";
    return NULL;
}

rootapp_state rootapp_begin(rootapp *application, const rootapp_export *exported, const evseat_room *room) {
    evseat_args args = {.known = &root_known_system, .room = room};
    const char *refusal;
    if (application == NULL) return ROOTAPP_REFUSED;
    memset(application, 0, sizeof *application);
    refusal = refusal_of(exported);
    if (refusal != NULL) return rootapp_say(application, refusal);
    args.foreign = exported->config->host;
    if (evseat_begin(&application->seat, &args, &application->report) != EVSEAT_OK) return rootapp_say_seat(application);
    application->foreign = exported->config;
    return ROOTAPP_GOING;
}

rootapp_state rootapp_turn(rootapp *application) {
    if (application == NULL || application->foreign == NULL) return ROOTAPP_REFUSED;
    if (evseat_turn(&application->seat, &application->report) != EVSEAT_OK) {
        application->foreign = NULL;
        return rootapp_say_seat(application);
    }
    if (!application->seat.done) return ROOTAPP_GOING;
    application->config = *application->foreign;
    application->config.host = &application->seat.hosting;
    application->foreign = NULL;
    return ROOTAPP_READY;
}
