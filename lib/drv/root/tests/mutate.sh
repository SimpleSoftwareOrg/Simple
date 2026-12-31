#!/bin/bash
# usage, from the repository root: lib/drv/root/tests/mutate.sh
# one line per mutant (directed tests failed or not, fuzz killed or not); the last line is SURVIVORS n,
# a survivor being a mutant that no directed test or no fuzz run kills (a group without a fuzz: its directed tests alone);
# a fuzz run starts from the inputs in <package>/tests/seeds/<fuzz>/ when that folder exists
export BUCK2_BIN=${BUCK2_BIN:-/home/mihail/orca-docker/dev-image/buck2}
red=0
bash tools/mutate.sh lib/drv/rootslots/src/ "//lib/drv/root:root_clock_test //lib/drv/root:root_bindings_test //lib/drv/root:root_store_test" //lib/drv/root:root_wiring_fuzz <<'LIST' || red=1
misbound tick: any entry is a tick@rootslots_wire.c@    if (entry != &clock_tick_entry) return false;\n@    if (entry == NULL) return false;\n
second tick of a subsystem taken@rootslots_wire.c@if (row == NULL || row->tick_kind != 0) return false;@if (row == NULL) return false;
refusal not bound to the clock@rootslots_wire.c@if (entry == &ev_rt_step_refused_entry) return root_slot_add(wiring, wish, ROOT_SLOT_CLOCK);@if (entry == &ev_rt_step_refused_entry) return true;
refusal bound to the socket slot@rootslots_wire.c@if (entry == &ev_rt_step_refused_entry) return root_slot_add(wiring, wish, ROOT_SLOT_CLOCK);@if (entry == &ev_rt_step_refused_entry) return root_slot_add(wiring, wish, ROOT_SLOT_SOCKET);
refusal of a system without ticks taken@rootslots_wire.c@    return lone_refusal(wiring, system, kind);\n@    return lone_refusal(wiring, system, kind) && false;\n
wake not bound to the clock slot@rootslots_wire.c@    row->wake_kind = wish->kind;\n    return root_slot_add(wiring, wish, ROOT_SLOT_CLOCK);\n@    row->wake_kind = wish->kind;\n    return true;\n
wake without its tick taken@rootslots_wire.c@    if (lone_wake(wiring, system, kind)) return true;\n@    if (lone_wake(wiring, system, kind) && false) return true;\n
unbound wake outlet skipped@rootslots_outlets.c@if (outlet_kind == EV_KIND_STEP_REFUSED || bound(wiring, index, outlet_kind)) continue;@if (outlet_kind == EV_KIND_STEP_REFUSED || root_entry_of(found, outlet_kind) == &clock_wake_entry || bound(wiring, index, outlet_kind)) continue;
drop takes wakes@rootslots_outlets.c@entry == &io_line_entry || entry == &clock_wake_entry ||@entry == &io_line_entry ||
call needs no blob_stored@rootslots_wire.c@    if (row.stored_kind == EVHOST_NONE) return false;\n    return keep_store@    if (row.stored_kind == EVHOST_NONE && false) return false;\n    return keep_store
call needs part and close again@rootslots_wire.c@    if (!add_answer_store(wiring, system, wish)) return false;@    if (!add_store(wiring, system, wish) || !add_answer_store(wiring, system, wish)) return false;
call row says it writes@rootslots_wire.c@.stored_only = true,@.stored_only = false,
store after a call keeps the answer row@rootslots_wire.c@        if (!row->stored_only) *known = *row;\n@
call after a store drops its writes@rootslots_wire.c@        if (!row->stored_only) *known = *row;\n@        *known = *row;\n
store needs no close@rootslots_wire.c@if (row.part_kind == EVHOST_NONE || row.close_kind == EVHOST_NONE || row.stored_kind == EVHOST_NONE) return false;@if (row.part_kind == EVHOST_NONE || row.stored_kind == EVHOST_NONE) return false;
store needs no part@rootslots_wire.c@if (row.part_kind == EVHOST_NONE || row.close_kind == EVHOST_NONE || row.stored_kind == EVHOST_NONE) return false;@if (row.close_kind == EVHOST_NONE || row.stored_kind == EVHOST_NONE) return false;
LIST
bash tools/mutate.sh lib/drv/blobs/src/ "//lib/drv/blobs:blobs_rows_test //lib/drv/blobs:blobs_init_test //lib/drv/blobs:blobs_parts_test" //lib/drv/blobs:blobs_rows_fuzz <<'LIST' || red=1
answer row must keep part and close apart@blobs_store.c@    if (row->stored_only) return true;\n@
part and close of an answer row are used@blobs_store.c@    return !row->stored_only && (row->part_kind == kind || row->close_kind == kind);@    return row->part_kind == kind || row->close_kind == kind;
part and close of a new answer row clash@blobs_store.c@    return !row->stored_only && (row_uses(earlier, row->part_kind)@    return (row_uses(earlier, row->part_kind)
stored kinds never clash@blobs_store.c@    if (row_uses(earlier, row->stored_kind)) return true;@    if (row_uses(earlier, row->stored_kind) && false) return true;
part may equal close@blobs_store.c@    if (row->part_kind == row->close_kind) return false;\n@
an answer row takes parts@blobs_names.c@if (row->system != system || row->stored_only) continue;@if (row->system != system) continue;
a close is taken as a part@blobs_names.c@        *is_close = row->close_kind == kind;@        *is_close = false;
LIST
bash tools/mutate.sh systems/venue/system/ "//apps/club/app:club_host_test" - <<'LIST' || red=1
venue inbox of four inputs again@venue_system.h@VENUE_INBOX_INPUTS = 5,@VENUE_INBOX_INPUTS = 4,
LIST
exit "$red"
