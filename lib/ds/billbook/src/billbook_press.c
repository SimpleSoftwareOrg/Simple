#include <stddef.h>

#include "lib/ds/billbook/src/billbook_internal.h"

static billbook_device *known_device(billbook *book, uint32_t device) {
    for (uint32_t index = 0; index < BILLBOOK_DEVICES; index++) {
        if (book->devices[index].device == device) return &book->devices[index];
    }
    return NULL;
}

static billbook_device *room_for_device(billbook *book, int64_t now_s) {
    billbook_device *quietest = &book->devices[0];
    for (uint32_t index = 0; index < BILLBOOK_DEVICES; index++) {
        if (book->devices[index].device == 0) return &book->devices[index];
        if (book->devices[index].last_s < quietest->last_s) quietest = &book->devices[index];
    }
    return now_s - quietest->last_s > BILLBOOK_QUIET_S ? quietest : NULL;
}

static billbook_answer count_number(billbook_device *device, uint32_t press) {
    uint64_t bit = 1;
    if (press > device->highest) {
        uint32_t ahead = press - device->highest;
        device->seen = (ahead < BILLBOOK_WINDOW ? device->seen << ahead : 0) | bit;
        device->highest = press;
        return BILLBOOK_DONE;
    }
    if (device->highest - press >= BILLBOOK_WINDOW) return BILLBOOK_PRESS_OLD;
    bit <<= device->highest - press;
    if ((device->seen & bit) != 0) return BILLBOOK_REPEATED;
    device->seen |= bit;
    return BILLBOOK_DONE;
}

billbook_answer billbook_count_press(billbook *book, const billbook_step *step) {
    billbook_device *device = NULL;
    billbook_answer answer = BILLBOOK_DONE;
    if (step->device == 0 || step->press == 0 || step->person == 0) return BILLBOOK_BAD_PRESS;
    device = known_device(book, step->device);
    if (device == NULL) {
        device = room_for_device(book, step->time_s);
        if (device == NULL) return BILLBOOK_DEVICES_FULL;
        *device = (billbook_device){.device = step->device, .last_s = step->time_s};
    }
    answer = count_number(device, step->press);
    if (answer == BILLBOOK_DONE && step->time_s > device->last_s) device->last_s = step->time_s;
    return answer;
}
