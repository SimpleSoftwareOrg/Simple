# desk guest guest_launch helper

Stateless builder of the QEMU command line for the desk guest.
`guest_launch_build` validates a `guest_launch_settings` value and writes the ordered arguments after the
program path as consecutive NUL-terminated arguments into the caller buffer, returning the argument count.
The program path `qemu-system-x86_64` is not written; the caller places it before these arguments.

## Emulator options and why

- `-name guest=<name>` sets the guest name from the settings.
- `-enable-kvm` runs the guest on KVM.
- `-nodefaults` suppresses implicit VGA, NIC, serial, monitor and other default devices.
- `-m <mib>` sets guest memory in MiB.
- `-smp <count>` sets the CPU count.
- `-drive file=<image>,if=virtio,media=disk` attaches the guest disk image as one virtio block device.
- `-device virtio-vga,edid=on,xres=1280,yres=800` fixes the display device at 1280x800 and offers only that
  EDID mode, so display resize is off at QEMU; the guest kiosk also disables resize.
- `-device virtio-keyboard-pci` supplies a keyboard for QMP `input-send-event` key input.
- `-device virtio-tablet-pci` supplies an absolute pointer for QMP `input-send-event` pointer input.
- `-qmp unix:<monitor>,server=on,wait=off` puts the QMP monitor on the Unix socket in server mode without wait.
- `-vnc unix:<console>` puts the VNC console on its Unix socket only, with no TCP listener.
- `-netdev tap,id=guestnet0,ifname=<tap>,script=no,downscript=no` attaches one tap backend to the existing
  host tap named in the settings and runs no emulator setup or teardown script.
- `-device virtio-net-pci,netdev=guestnet0` adds one network device on that tap, with no extra NIC.
- `-virtfs local,path=<share>,mount_tag=media,security_model=none,readonly=on` shares the folder read-only
  through in-process 9p.

No guest agent, clipboard, USB redirection, shell, TCP listener or script option is emitted.

## Share choice

The read-only share is 9p, built into the emulator with no second process. virtio-fs stays the open choice of
`docs/posting/desk.md` section 10; it would need a second process, `virtiofsd`, serving the folder beside QEMU.

## Limits and failure cases

- Result codes: 0 ok, 1 null argument, 2 path not absolute, 3 path over 256 bytes, 4 path control byte,
  5 path comma, 6 path `..` segment, 7 memory, 8 CPU count, 9 guest name, 10 tap name, 11 argument count,
  12 argument bytes, 13 output buffer too small.
- Paths are absolute, 1..256 bytes, with no byte below 0x20, no 0x7f, no `,` and no `..` segment.
- Memory is 1024..16384 MiB; CPU count is 1..8.
- Guest name is 1..32 bytes and tap name is 1..15 bytes, both only `[a-z0-9-]`.
- The finished list is limited to 256 arguments and 65,536 bytes including each terminating NUL.
- The output buffer is all or nothing: a buffer smaller than the finished list returns code 13,
  writes nothing and returns count 0.
- Every refusal leaves count 0 and the buffer untouched, after checking arguments, image, monitor and
  console and share paths, memory, CPUs, guest name and tap name in that order.

## Wire layout

Arguments are packed back to back as NUL-terminated byte strings in argv order. The returned count is 26 for
the current list, and the list length includes every NUL terminator.

## Open work left to the process driver

This helper only builds the argument list. Starting the process, setting socket modes, creating the tap and
firewall, checking the running emulator and handling restarts belong to the later process driver work
(issues #287, #290 and #291), not here.

## Files

- `guest_launch.h`: result codes, limits, settings struct and the one function.
- `src/guest_launch.c`: validation, counting pass, write pass and the argument list.
- `tests/guest_launch_build_test.c`: exact whole list, socket paths, buffer size and listener checks.
- `tests/guest_launch_refuse_test.c`: every refusal and boundary value.
- `tests/guest_launch_fuzz.c`: libFuzzer target over settings-derived bytes.
