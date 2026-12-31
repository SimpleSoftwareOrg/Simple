#include <stddef.h>

#include "lib/drv/rootapp/src/rootapp_internal.h"

static bool seated(rootapp *application, const void **context) {
    const ev_application *foreign = application->foreign->host->application;
    if (*context == NULL) return true;
    for (uint16_t index = 0; index < foreign->system_count; index++) {
        if (*context != foreign->systems[index]) continue;
        *context = &application->seat.systems[index];
        return true;
    }
    return false;
}

bool rootapp_contexts(rootapp *application) {
    root_config *config = &application->config;
    if (config->check_context != NULL) return false;
    if (config->key_page != NULL) {
        application->key_page = *config->key_page;
        config->key_page = &application->key_page;
        if (!seated(application, &application->key_page.asks.context) || !seated(application, &application->key_page.screen.context)) return false;
    }
    if (config->line != NULL) {
        application->line = *config->line;
        config->line = &application->line;
        if (!seated(application, &application->line.context)) return false;
    }
    return seated(application, &config->media_fate.context) && seated(application, &config->exports.context);
}
