# apps/desk/guest_cfg: the settings of the desk's guest

Reads the `guest_*` lines of the desk's settings file and makes the `guest_launch_settings` from which
`systems/desk/guest/guest_launch` builds QEMU's argument list. Pure C: no allocation, no I/O, no writable static data.

- `guest_cfg_key_known`: is this one of the settings below.
- `guest_cfg_take`: checks one value and stores it. `NULL` means taken; otherwise the text is the reason, and nothing changed.
- `guest_cfg_resolve`: all values together. A missing one is filled from the two defaults, or named with `missing`.
- `guest_cfg_explain`: turns a refusal of `guest_launch_build` into the name of a setting and a reason.

| Setting | Value |
|---|---|
| `guest_name` | 1 to 32 bytes of `a-z`, `0-9`, `-` |
| `guest_kernel_path`, `guest_initrd_path` | the kernel, and its first file system; only the second may be absent |
| `guest_image_path` | the system disk, qcow2, opened read-only |
| `guest_profile_path` | the browser's profile disk, qcow2 with LUKS |
| `guest_profile_key_path` | the file with that disk's key |
| `guest_filter_socket_path` | the Unix socket of the filter, the guest's one way out |
| `guest_run_folder_path` | the folder of this run: `config/`, `console.log`, `stop.sock`, `qemu.pid` |
| `guest_shared_folder_path` | the pictures; default `guest_media_dir`, then the worker's `--guest-media-dir` |
| `guest_reader_socket_path` | the page reader's line |
| `guest_monitor_socket_path` | QEMU's monitor; default the worker's `--socket` |
| `guest_console_socket_path` | the screen, VNC |
| `guest_memory_mib`, `guest_cpu_count` | 1024 to 16384, and 1 to 8 |

`guest_tap_name` is refused with `replaced_by_guest_filter_socket_path`: the guest has no network card on the host any more.

Limits of paths are in `systems/desk/guest/guest_launch/README.md`. The key file's content is never read here; only its path
goes into the list.

## Reasons

`argument`, `path_not_absolute`, `path_too_long`, `path_control_byte`, `path_comma`, `path_dotdot`, `path_not_plain`,
`memory_out_of_range`, `cpu_out_of_range`, `guest_name_invalid`, `not_a_number`, `duplicate`, `missing`, `unknown_setting`,
`replaced_by_guest_filter_socket_path`, `argument_count_exceeded`, `argument_bytes_exceeded`, `buffer_too_small`,
`private_path_in_a_folder_of_the_guest`, `path_used_twice`, `invalid`.
