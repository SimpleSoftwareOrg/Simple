#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/screen/screen_run/screen_run.h"

static const char START[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"start\",\"surfaceId\":\"run\","
                            "\"sourceComponentId\":\"run_start\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                            "\"context\":{}}}";
static const char STOP[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"stop\",\"surfaceId\":\"run\","
                           "\"sourceComponentId\":\"run_stop\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                           "\"context\":{}}}";
static const char ADD[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"add\",\"surfaceId\":\"skeleton\","
                          "\"sourceComponentId\":\"add_button\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                          "\"context\":{}}}";
static const char START_ELSEWHERE[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"start\",\"surfaceId\":\"skeleton\","
                                      "\"sourceComponentId\":\"run_start\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                                      "\"context\":{}}}";
static const char STOP_FROM_START[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"stop\",\"surfaceId\":\"run\","
                                      "\"sourceComponentId\":\"run_start\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                                      "\"context\":{}}}";

static screen_run_scratch room;

static uint8_t button_of(const char *line) {
    memset(&room.event, 0, sizeof room.event);
    if (!a2ui_decode_line(&room.wire, core_str_from_cstr(line), &room.event)) return UINT8_MAX;
    return screen_run_button(&room.event);
}

static void t_run_buttons_are_named(ctest_t *test) {
    CHECK_EQ_U64(test, button_of(START), RUN_BUTTON_START);
    CHECK_EQ_U64(test, button_of(STOP), RUN_BUTTON_STOP);
    CHECK_EQ_U64(test, button_of(ADD), SCREEN_RUN_NONE);
    CHECK_EQ_U64(test, button_of(START_ELSEWHERE), SCREEN_RUN_NONE);
    CHECK_EQ_U64(test, button_of(STOP_FROM_START), SCREEN_RUN_NONE);
    CHECK_EQ_U64(test, screen_run_button(NULL), SCREEN_RUN_NONE);
}

static void t_the_module_emits_the_run_kind(ctest_t *test) {
    const ev_handler *handler = &screen_run_module.handlers[0];
    CHECK_EQ_STR(test, screen_run_module.name, "screen.run");
    CHECK_EQ_U64(test, screen_run_module.handler_count, 1u);
    CHECK_EQ_U64(test, handler->kind, SCREEN_UI_ACTION);
    CHECK_EQ_U64(test, handler->emit_count, 1u);
    CHECK_EQ_U64(test, handler->emits[0].kind, RUN_SCREEN_PRESSED);
    CHECK(test, handler->emits[0].entry == &run_screen_pressed_entry);
    CHECK_EQ_U64(test, screen_run_module.scratch_bytes, sizeof(screen_run_scratch));
    CHECK_EQ_U64(test, screen_run_module.state_bytes, 0u);
}

CTEST_SUITE("screen_run",
            {"run_buttons_are_named", t_run_buttons_are_named},
            {"the_module_emits_the_run_kind", t_the_module_emits_the_run_kind})
