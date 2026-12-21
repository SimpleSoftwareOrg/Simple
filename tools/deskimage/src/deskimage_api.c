#include "tools/deskimage/deskimage.h"

bool deskimage_validate_hostname(deskimage_work *work, core_str_t candidate) {
    if (work == NULL) {
        return false;
    }
    deskimage_error_clear(&work->error);
    return deskimage_hostname_check(&work->error, candidate, NULL, 0u);
}

bool deskimage_validate_interface(deskimage_work *work, core_str_t candidate) {
    if (work == NULL) {
        return false;
    }
    return deskimage_interface_check(&work->error, candidate);
}

bool deskimage_parse_address(deskimage_work *work, const char *role, core_str_t candidate,
                             deskimage_address *out) {
    if (work == NULL) {
        return false;
    }
    return deskimage_address_parse(&work->error, role, candidate, out);
}
