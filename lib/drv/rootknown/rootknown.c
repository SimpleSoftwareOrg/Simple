#include "lib/drv/rootknown/rootknown.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/export/catalog/export_catalog.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/upload/catalog/upload_catalog.h"

static const ev_entry *const known_entries[] = {
    &http_received_entry, &http_refused_entry, &http_closed_entry, &http_send_entry, &http_send_blob_entry,
    &io_line_entry, &io_blob_part_entry, &io_blob_close_entry, &io_blob_stored_entry, &clock_tick_entry,
    &clock_wake_entry, &hooks_received_entry, &outcall_request_entry, &outcall_answered_entry,
    &outcall_request_blobs_entry, &outcall_answered_blobs_entry, &outcall_request_headers_entry,
    &outcall_answered_headers_entry, &upload_asked_entry, &upload_finished_entry, &upload_sent_entry,
    &upload_answer_entry, &upload_revoked_entry, &upload_serve_entry, &upload_sweep_entry, &export_write_entry,
    &export_written_entry, &export_drop_entry, &outcall_want_entry, &outcall_go_entry, &outcall_result_entry,
    &outcall_done_entry, &upload_part_put_entry,
};

static const ev_catalog known_catalog = {
    .name = "host.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = known_entries,
    .entry_count = sizeof known_entries / sizeof known_entries[0],
};

const ev_system root_known_system = {.name = "host", .foreign = &known_catalog};
