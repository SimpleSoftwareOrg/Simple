# desk guest guest_launch helper

Stateless builder of the QEMU command line for the desk guest.
`guest_launch_build` validates a `guest_launch_settings` value and writes the ordered arguments after the
program path as consecutive NUL-terminated arguments into the caller buffer, returning the argument count.
The program path `qemu-system-x86_64` is not written; the caller places it before these arguments.
`guest_launch_text_status`, `guest_launch_memory_status` and `guest_launch_cpu_status` judge one value alone.

The list is the one of `tools/desk/start.sh`, argument for argument: a guest started by either is the same machine. Whoever
changes one changes the other; `tests/guest_launch_build_test.c` pins the whole list.

## Emulator options and why

- `-machine q35,accel=kvm,i8042=off,dump-guest-core=off -cpu host`: KVM; no second keyboard; no memory of the guest in a dump.
- `-nodefaults -no-user-config`: no device and no option that is not in this list.
- `-sandbox on,obsolete=deny,resourcecontrol=deny`: QEMU's own system call filter. `spawn` stays allowed, since the way out is
  a program that QEMU starts for each connection.
- `-kernel`, `-initrd`, `-append`: the host starts the kernel directly, no boot menu. `-initrd` is left out when it is not set.
- `-no-reboot`, `-serial file:<run>/console.log`: a guest that crashes ends; its last words are in the log.
- `-drive ...,readonly=on`: the system disk cannot be written. What the guest changes there lives in its memory and is gone
  with it.
- `-object secret,id=profile-key,file=<key>` and the second `-drive`: the profile disk is LUKS inside qcow2. Only the key
  file's path is in the list, never the key: any user of the host can read a process's arguments. The file must belong to the
  user that runs QEMU and have mode `0600` or `0400`. This helper does not open it.
- `-device virtio-vga,edid=on,xres=1280,yres=800`: one fixed screen size.
- `-device virtio-keyboard-pci`, `-device virtio-tablet-pci`: keys and an absolute pointer for the monitor.
- `-netdev user,id=net,restrict=on,ipv6=off,guestfwd=tcp:10.0.2.100:3128-cmd:...`: the guest reaches one address and one port,
  and behind it the filter's Unix socket (`tools/desk/filter`). No card on the host, no route, no name server, no other forward.
- `-virtfs` twice, both read-only: `config` (Chrome's policy and the start page) and `media` (the pictures).
- `-device virtio-serial-pci`, `-chardev`, `-device virtserialport,...,name=desk.read`: the page reader's line.
- `-qmp` twice: the desk's monitor, and `stop.sock` for a clean stop while the desk holds the first.
- `-vnc unix:<console>`: the screen, on a Unix socket only.
- `-trace enable=virtio_input_queue_full`: a line in QEMU's output when a key or a click was lost.
- `-pidfile <run>/qemu.pid`: how the stop script finds the process.

No guest agent, clipboard, USB, shell, TCP listener on the host, network card on the host or script option is emitted.

## Limits and failure cases

- Result codes: 0 ok, 1 null argument, 2 path not absolute, 3 path too long, 4 path control byte, 5 path comma,
  6 path `..` segment, 7 memory, 8 CPU count, 9 guest name, 10 path not plain, 11 argument count, 12 argument bytes,
  13 output buffer too small, 14 a private path in a folder that the guest sees, 15 one path used twice.
- Paths are absolute, with no byte below 0x20, no 0x7f, no `,` and no `..` segment. At most 256 bytes; the four sockets 107, as
  the kernel takes no longer one; the run folder 97, so that `/stop.sock` still fits.
- The guest sees two folders, the shared one and `<run>/config`, and QEMU reads them with the rights of its user, whatever a file's
  mode is. So the profile, its key, the run folder and the four sockets may lie in neither. The run folder may hold the shared one.
- The profile, its key, the run folder, the four sockets and `<run>/stop.sock`, `<run>/console.log` and `<run>/qemu.pid` are all different.
- Both rules compare the written paths segment by segment, so `//` and `/./` hide nothing. They do not see a symbolic link.
- The filter's socket has only letters, digits, `/`, `-`, `_` and `.`: QEMU splits the forward's command at spaces.
- Memory is 1024..16384 MiB; CPU count is 1..8; the guest name is 1..32 bytes of `[a-z0-9-]`.
- The finished list is limited to 256 arguments and 65,536 bytes including each terminating NUL.
- The output buffer is all or nothing: a buffer smaller than the finished list returns code 13,
  writes nothing and returns count 0.
- Every refusal leaves count 0 and the buffer untouched. The texts are checked in the order of the enum, then against each other, then memory, then CPUs.

## Wire layout

Arguments are packed back to back as NUL-terminated byte strings in argv order. The returned count is 59 for the current list,
57 without `-initrd`, and the list length includes every NUL terminator.

## Not here

This helper only builds the list. Before the start, `tools/desk/start.sh` also checks the key file and the image, writes `config/`,
and sets the limits of the process (no swap, no core dump, memory, number of processes, size of files). The later process driver
(issues #287, #290 and #291) has to do the same.

## Files

- `guest_launch.h`: result codes, limits, settings struct and the functions.
- `src/guest_launch.c`: the table of arguments, the counting pass and the write pass.
- `src/guest_launch_check.c`: validation.
- `src/guest_launch_apart.c`: how the paths lie to each other.
- `tests/guest_launch_build_test.c`: exact whole list, paths, the one way out, buffer size.
- `tests/guest_launch_refuse_test.c`: every refusal and boundary value.
- `tests/guest_launch_fuzz.c`: libFuzzer target over settings-derived bytes.
