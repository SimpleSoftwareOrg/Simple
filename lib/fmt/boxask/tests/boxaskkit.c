#include "lib/fmt/boxask/tests/boxaskkit.h"

#include "lib/base/core/buf.h"

const char boxaskkit_image[] = "agent@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c";

const char boxaskkit_ask[] =
    "boxask 1\n"
    "name factory-42\n"
    "image agent@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c\n"
    "user 1000\n"
    "group 1001\n"
    "processor 1500\n"
    "memory 4294967296\n"
    "operations 800\n"
    "processes 256\n"
    "seconds 3600\n"
    "write /srv/factory/runs/42 /work/repo\n"
    "read /srv/factory/briefs/42 /work/brief\n"
    "socket /run/example/way.sock /run/way.sock\n"
    "word factory-agent\n"
    "word task.json\n"
    "end\n";

const char boxaskkit_policy[] =
    "boxpolicy 1\n"
    "client /usr/bin/docker\n"
    "user 1000\n"
    "group 1001\n"
    "processor 1500\n"
    "memory 4294967296\n"
    "operations 800\n"
    "processes 256\n"
    "seconds 3600\n"
    "disk /dev/example\n"
    "read /srv/factory\n"
    "write /srv/factory/runs\n"
    "offline /srv/factory/secrets\n"
    "socket /run/example/way.sock\n"
    "start bridge factory-agent agent@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c\n"
    "start none factory-harvest agent@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c\n"
    "scratch 1048576 /run/scratch\n"
    "end\n";

bool boxaskkit_with(char text[BOXASKKIT_TEXT], const char *sample, const char *old, const char *next) {
    core_str_t before;
    core_str_t after;
    core_buf_t into;
    if (!core_str_split_once(core_str_from_cstr(sample), core_str_from_cstr(old), &before, &after)) return false;
    if (!core_buf_init(&into, text, BOXASKKIT_TEXT)) return false;
    core_buf_put_str(&into, before);
    core_buf_put_str(&into, core_str_from_cstr(next));
    core_buf_put_str(&into, after);
    return !core_buf_overflow(&into);
}
