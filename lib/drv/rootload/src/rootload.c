#include "lib/drv/rootload/rootload.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/rootload/src/rootload_internal.h"

enum { LABEL_DIGITS = 12, BOUNDARY_NUMBERS = ROOTAPP_NUMBERS };

static const char LABEL_START[] = "app-";
static const char ORDER_FILE[] = "order";
static const uint32_t boundary[BOUNDARY_NUMBERS] = {ROOTAPP_CONTRACT, ROOTAPP_TEXT_0, ROOTAPP_TEXT_1, ROOTAPP_TEXT_2, ROOTAPP_TEXT_3, ROOTAPP_SHAPE};

_Static_assert((int)ROOTORDER_DIGEST_BYTES == (int)PDL_DIGEST_BYTES, "an order names a digest of the loader");
_Static_assert(sizeof LABEL_START + LABEL_DIGITS == ROOTLOAD_LABEL_BYTES, "the label holds the start of the digest");

static void keep_sentence(rootload *load, core_str_t what, core_str_t why) {
    core_buf_t line;
    if (!core_buf_init(&line, load->sentence, sizeof load->sentence)) return;
    core_buf_put_str(&line, what);
    core_buf_put_str(&line, why);
}

bool rootload_say(rootload *load, rootload_told told) {
    keep_sentence(load, core_str_from_cstr(told.what), core_str_from_cstr(told.why));
    return false;
}

static bool say_for_now(rootload *load, rootload_told told) {
    load->may_pass = true;
    return rootload_say(load, told);
}

static const char *why_of(const pdl_file *file, pdl_result result) {
    if (result == PDL_DIGEST) return "it is not the file of this digest";
    if (result == PDL_NUMBERS) return "it was built for another version of the program";
    if (result == PDL_SYMBOL) return "it holds no application";
    if (result == PDL_SHAPE) return "it is no file that stands alone";
    if (result == PDL_SIZE) return "it is empty or too large";
    if (result == PDL_STATIC) return "this program was built without a loader";
    return file->reason[0] != '\0' ? file->reason : pdl_result_name(result);
}

static bool order_taken(rootload *load, int32_t file) {
    char text[ROOTORDER_TEXT_BYTES];
    size_t length = 0;
    if (rootload_text(file, text, &length) && rootorder_read((core_str_t){text, length}, &load->order)) return true;
    return say_for_now(load, (rootload_told){"the order is not whole", ""});
}

static bool order_read(rootload *load, int32_t folder, bool own_allowed) {
    int32_t file = pdl_source(folder, ORDER_FILE);
    bool taken;
    if (file < 0) return say_for_now(load, (rootload_told){"there is no order in the folder of the application", ""});
    if (rootload_held(file, folder, own_allowed)) taken = order_taken(load, file);
    else taken = rootload_say(load, (rootload_told){"the order could be changed by this program or by others", ""});
    rootload_shut(file);
    return taken;
}

static pdl_order file_order(const rootload *load, int32_t source) {
    return (pdl_order){.source = source, .digest = load->order.digest, .symbol = "simple_application", .label = load->label,
                       .numbers = boundary, .number_count = BOUNDARY_NUMBERS};
}

static bool contract_refused(rootload *load) {
    core_buf_t line;
    if (!core_buf_init(&line, load->sentence, sizeof load->sentence)) return false;
    core_buf_put_str(&line, core_str_from_cstr("the application is refused: it was built for the boundary "));
    core_buf_put_u64(&line, load->file.found);
    core_buf_put_str(&line, core_str_from_cstr(", this program has "));
    core_buf_put_u64(&line, ROOTAPP_CONTRACT);
    return false;
}

static bool file_refused(rootload *load, pdl_result result) {
    load->may_pass = pdl_may_pass(&load->file, result);
    if (result == PDL_NUMBERS && load->file.found != ROOTAPP_CONTRACT) return contract_refused(load);
    return rootload_say(load, (rootload_told){"the application is refused: ", why_of(&load->file, result)});
}

static bool file_taken(rootload *load, int32_t source) {
    const pdl_order order = file_order(load, source);
    pdl_result result;
    result = pdl_begin(&load->file, &order);
    return result == PDL_GOING || file_refused(load, result);
}

static bool file_read(rootload *load, int32_t folder, bool own_allowed) {
    int32_t source = pdl_source(folder, load->order.name);
    bool taken;
    load->is_gone = source < 0 && rootload_is_missing();
    if (source < 0) return say_for_now(load, (rootload_told){"the ordered application is not there: ", load->order.name});
    memcpy(load->label, LABEL_START, sizeof LABEL_START - 1u);
    memcpy(load->label + sizeof LABEL_START - 1u, load->order.name, LABEL_DIGITS);
    if (rootload_held(source, folder, own_allowed)) taken = file_taken(load, source);
    else taken = rootload_say(load, (rootload_told){"the application could be changed by this program or by others", ""});
    rootload_shut(source);
    return taken;
}

static bool folder_held(rootload *load, int32_t folder, const rootload_place *place) {
    if (rootload_held(folder, folder, place->own_allowed)) return true;
    return rootload_say(load, (rootload_told){"the folder of the application could be changed by this program or by others", ""});
}

static bool order_wanted(rootload *load, int32_t folder, const rootload_place *place) {
    if (!folder_held(load, folder, place)) return false;
    if (place->digest != NULL) return rootorder_name(&load->order, place->digest);
    return order_read(load, folder, place->own_allowed) && load->order.number > place->after;
}

static bool file_wanted(rootload *load, int32_t folder, const rootload_place *place) {
    return order_wanted(load, folder, place) && file_read(load, folder, place->own_allowed);
}

static int32_t no_folder(rootload *load, const char *what, core_str_t which) {
    keep_sentence(load, core_str_from_cstr(what), which);
    return -1;
}

static int32_t folder_kept(rootload *load, const char *folder) {
    core_str_t path = core_str_from_cstr(folder);
    rootload_way way = {.user = rootload_user()};
    int32_t found;
    if (path.len == 0 || path.ptr[0] != '/') return no_folder(load, "the folder of the application needs its whole path, from / on", (core_str_t){"", 0});
    found = rootload_walk(pdl_folder("/"), path, &way);
    if (found >= 0) return found;
    return no_folder(load, "on the way to the application, this is missing, is a link, or could be changed by others: ",
                     (core_str_t){path.ptr, way.judged == 0 ? 1u : way.judged});
}

static int32_t folder_own(rootload *load, const char *folder) {
    int32_t found = pdl_folder(folder);
    return found >= 0 ? found : no_folder(load, "the folder of the application is missing, or a link", (core_str_t){"", 0});
}

typedef bool (*folder_step)(rootload *load, int32_t folder, const rootload_place *place);

static bool in_folder(rootload *load, const rootload_place *place, folder_step step) {
    int32_t folder;
    bool taken;
    memset(load, 0, sizeof *load);
    folder = place->own_allowed ? folder_own(load, place->folder) : folder_kept(load, place->folder);
    if (folder < 0) return false;
    taken = step(load, folder, place);
    rootload_shut(folder);
    return taken;
}

bool rootload_peek(rootload *load, const rootload_place *place) {
    return in_folder(load, place, order_wanted);
}

bool rootload_begin(rootload *load, const rootload_place *place) {
    return in_folder(load, place, file_wanted);
}

rootapp_state rootload_turn(rootload *load) {
    const pdl_order order = file_order(load, -1);
    pdl_result result = pdl_turn(&load->file, &order);
    if (result == PDL_GOING) return ROOTAPP_GOING;
    if (result != PDL_OK) return file_refused(load, result) ? ROOTAPP_READY : ROOTAPP_REFUSED;
    load->exported = load->file.exported;
    return ROOTAPP_READY;
}

bool rootload_ordered(rootload *load, const rootload_place *place) {
    rootapp_state state = rootload_begin(load, place) ? ROOTAPP_GOING : ROOTAPP_REFUSED;
    while (state == ROOTAPP_GOING) state = rootload_turn(load);
    return state == ROOTAPP_READY;
}

bool rootload_close(rootload *load) {
    if (pdl_close(&load->file) != PDL_OK) return false;
    load->exported = NULL;
    return true;
}
