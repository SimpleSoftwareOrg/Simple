#include "systems/money/pos/items/src/items_glue.h"
#include "systems/money/pos/items/tests/items_direct.h"

#include <string.h>

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    direct_sink *sink = out->host;
    uint32_t index = sink->reserves++;
    if (index >= DIRECT_RECORDS || length > DIRECT_RECORD_BYTES) return NULL;
    sink->kinds[index] = kind;
    sink->lengths[index] = length;
    return sink->bytes[index];
}

static void direct_commit(ev_out *out) {
    direct_sink *sink = out->host;
    sink->commits++;
}

static const ev_handler *direct_find(uint16_t kind) {
    for (uint32_t index = 0; index < items_module.handler_count; index++) {
        if (items_module.handlers[index].kind == kind) return &items_module.handlers[index];
    }
    return NULL;
}

static const ev_out_ops direct_out_ops = {.reserve = direct_reserve, .commit = direct_commit};

void items_direct_run(const direct_call *call, direct_sink *sink) {
    ev_view_read reads[1] = {{.state = call->menu, .bytes = sizeof(items_menu)}};
    ev_view view = {.reads = reads, .read_count = call->menu == NULL ? 0u : 1u};
    ev_out out = {.ops = &direct_out_ops, .host = sink};
    ev_head head = {.len = call->payload_bytes, .kind = call->kind, .seq = 1, .time_us = 1};
    const ev_handler *handler = direct_find(call->kind);
    memset(sink, 0, sizeof *sink);
    if (handler != NULL) handler->handle(&view, &head, call->payload, &out);
}

static void items_fold_cat_rest(items_menu *menu, const ev_head *head, const void *payload) {
    if (head->kind == POS_CATEGORY_APPLIED) {
        pos_category_applied event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_category_applied(menu, head, &event);
    } else if (head->kind == POS_CATEGORY_FAILED) {
        pos_failure event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_category_failed(menu, head, &event);
    } else if (head->kind == POS_CATEGORY_HELD) {
        pos_failure event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_category_held(menu, head, &event);
    } else if (head->kind == POS_CATEGORY_DROPPED) {
        pos_group_id event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_category_dropped(menu, head, &event);
    }
}

static void items_fold_cat(items_menu *menu, const ev_head *head, const void *payload) {
    if (head->kind == POS_CATEGORY_SET) {
        pos_category_set event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_category_set(menu, head, &event);
    } else if (head->kind == POS_CATEGORY_GONE) {
        pos_group_id event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_category_gone(menu, head, &event);
    } else if (head->kind == POS_CATEGORY_CHANGE_SET) {
        pos_category_change_set event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_category_change_set(menu, head, &event);
    } else {
        items_fold_cat_rest(menu, head, payload);
    }
}

static void items_fold_change_rest(items_menu *menu, const ev_head *head, const void *payload) {
    if (head->kind == POS_CHANGE_FAILED) {
        pos_failure event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_change_failed(menu, head, &event);
    } else if (head->kind == POS_CHANGE_HELD) {
        pos_failure event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_change_held(menu, head, &event);
    } else if (head->kind == POS_REJECTED) {
        pos_rejected event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_rejected(menu, head, &event);
    } else {
        items_fold_cat(menu, head, payload);
    }
}

static void items_fold_change(items_menu *menu, const ev_head *head, const void *payload) {
    if (head->kind == POS_CHANGE_SET) {
        pos_change_set event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_change_set(menu, head, &event);
    } else if (head->kind == POS_CHANGE_NAMED) {
        pos_change_named event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_change_named(menu, head, &event);
    } else if (head->kind == POS_CHANGE_APPLIED) {
        pos_change_applied event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_change_applied(menu, head, &event);
    } else {
        items_fold_change_rest(menu, head, payload);
    }
}

static void items_fold_group(items_menu *menu, const ev_head *head, const void *payload) {
    if (head->kind == POS_ITEM_DROPPED) {
        pos_key event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_item_dropped(menu, head, &event);
    } else if (head->kind == POS_GROUP_SET) {
        pos_group event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_group_set(menu, head, &event);
    } else if (head->kind == POS_GROUP_DROPPED) {
        pos_group_id event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_group_dropped(menu, head, &event);
    } else {
        items_fold_change(menu, head, payload);
    }
}

void items_direct_fold(items_menu *menu, uint16_t kind, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = 1};
    if (kind == POS_ITEM_SET) {
        pos_item_set event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_item_set(menu, &head, &event);
    } else if (kind == POS_ITEM_NAMED) {
        pos_item_named event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_item_named(menu, &head, &event);
    } else if (kind == POS_ITEM_GONE) {
        pos_key event;
        memcpy(&event, payload, sizeof event);
        items_menu_on_item_gone(menu, &head, &event);
    } else {
        items_fold_group(menu, &head, payload);
    }
}

pos_rejected items_direct_rejected(const direct_sink *sink, uint32_t index) {
    pos_rejected rejected;
    memset(&rejected, 0xFF, sizeof rejected);
    if (index < DIRECT_RECORDS && index < sink->commits && sink->kinds[index] == POS_REJECTED) {
        memcpy(&rejected, sink->bytes[index], sizeof rejected);
    }
    return rejected;
}
