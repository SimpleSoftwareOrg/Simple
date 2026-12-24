#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/boxorder/boxorder.h"

static const char *const boxorder_endings[] = {".order", ".hold", ".out", ".err", ".stop"};

bool boxorder_name(char name[BOXORDER_NAME_BYTES], const attemptfile_key *key, boxorder_file file) {
    char spec[ATTEMPTFILE_NAME_BYTES];
    core_str_t stem;
    core_buf_t into;
    if ((uint32_t)file > BOXORDER_STOP || !attemptfile_name_write(spec, key, ATTEMPTFILE_SPEC)) {
        return false;
    }
    if (!core_str_split_once(core_str_from_cstr(spec), core_str_from_cstr("."), &stem, NULL) || !core_buf_init(&into, name, BOXORDER_NAME_BYTES)) {
        return false;
    }
    core_buf_put_str(&into, stem);
    core_buf_put_str(&into, core_str_from_cstr(boxorder_endings[file]));
    return !core_buf_overflow(&into);
}
