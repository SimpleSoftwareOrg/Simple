#!/bin/bash
# usage, from the repository root: lib/rt/rawfile/tests/mutate.sh
# mutants of rawfile_resolve (P710a, format2.md 5.1): one line per mutant (directed tests failed or not, the
# repeatable open fuzz killed or not); the last line is SURVIVORS n, a survivor being a mutant that no directed
# test or no fuzz run kills
export BUCK2_BIN=${BUCK2_BIN:-/home/mihail/orca-docker/dev-image/buck2}
exec bash tools/mutate.sh lib/rt/rawfile/src/ "//lib/rt/rawfile:rawfile_resolve_test //lib/rt/rawfile:rawfile_reference_test" //lib/rt/rawfile:rawfile_open_fuzz <<'LIST'
range: <= becomes <@rawfile_resolve.c@return origin_bytes <= limit@return origin_bytes < limit
range: the synced end instead of the group@rawfile_resolve.c@uint64_t limit = record->group < file->synced_end ? record->group : file->synced_end;@uint64_t limit = file->synced_end;
range: the group instead of the synced end@rawfile_resolve.c@uint64_t limit = record->group < file->synced_end ? record->group : file->synced_end;@uint64_t limit = record->group < file->synced_end ? record->group : record->group;
range: an offset past the limit not refused@rawfile_resolve.c@if (origin_bytes == 0 || record->origin.offset > limit) return false;@if (origin_bytes == 0) return false;
type not checked@rawfile_resolve.c@if (origin->type != RAWFILE_EVENT) return false;@
system not checked@rawfile_resolve.c@if (origin->system != record->origin.system || origin->head.seq@if (origin->head.seq
seq not checked@rawfile_resolve.c@ || origin->head.seq != record->origin.seq) return false;@) return false;
len not checked@rawfile_resolve.c@return origin->head.len == record->head.len && origin->head.time_us@return origin->head.time_us
time not checked@rawfile_resolve.c@ && origin->head.time_us == record->head.time_us;@;
crc compare gone@rawfile_resolve.c@return origin->crc == record->origin.crc;@return true;
format 1 payload compare gone@rawfile_resolve.c@return memcmp(record->payload, origin->payload, record->head.len) == 0;@return true;
read size 8 more@rawfile_resolve.c@read_origin(file, record->origin.offset, window, origin_bytes);@read_origin(file, record->origin.offset, window, origin_bytes + 8u);
read size 8 less@rawfile_resolve.c@read_origin(file, record->origin.offset, window, origin_bytes);@read_origin(file, record->origin.offset, window, origin_bytes - 8u);
payload not set@rawfile_resolve.c@    record->payload = origin.payload;\n@
LIST
