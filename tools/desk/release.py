#!/usr/bin/python3 -I
"""Lets go of every key and mouse button in the guest. Usage: release.py RUN_FOLDER. Standard library only.

It speaks to QEMU's control socket, not to the screen socket: QEMU drops a release from the screen socket when it thinks that the key is up, and a
press with a release would type the key. A release from here always reaches the guest, and does nothing when the key is up."""
import json
import os
import socket
import sys
import time

KEYS = [*"shift shift_r ctrl ctrl_r alt alt_r meta_l meta_r menu ret kp_enter spc tab backspace delete esc".split(), *"abcdefghijklmnopqrstuvwxyz0123456789",
        *"minus equal bracket_left bracket_right semicolon apostrophe grave_accent backslash comma dot slash less".split(),
        *"up down left right home end pgup pgdn insert caps_lock num_lock scroll_lock print pause".split(), *(f"f{number}" for number in range(1, 13)),
        *(f"kp_{number}" for number in range(10)), *"kp_decimal kp_add kp_subtract kp_multiply kp_divide".split()]
BUTTONS = ["left", "middle", "right", "side", "extra"]
TOGETHER = 16  # QEMU's queue to the guest holds 64 events. It drops a whole command that does not fit, and still answers that all is well
PAUSE = 0.02
ROUNDS, AGAIN = 6, 0.5
SECONDS = 5


def commands():
    ups = [{"type": "key", "data": {"down": False, "key": {"type": "qcode", "data": name}}} for name in KEYS]
    ups += [{"type": "btn", "data": {"down": False, "button": name}} for name in BUTTONS]
    return [{"execute": "input-send-event", "arguments": {"events": ups[start:start + TOGETHER]}} for start in range(0, len(ups), TOGETHER)]


def ask(file, command):
    file.write(json.dumps(command) + "\n")
    file.flush()
    while True:
        answer = json.loads(file.readline() or '{"error": 0}')
        if "return" in answer:
            return
        if "error" in answer:
            raise OSError("QEMU refused a command")


class Losses:
    """How often QEMU threw away a key or a click, because the guest did not take them. start.sh switches the trace on."""
    word = b"virtio_input_queue_full"

    def __init__(self, run):
        self.path, self.rest = run + "/qemu.log", b""
        self.place = os.stat(self.path).st_size

    def new(self):
        """The count since the last question. Reads only what is new in the log."""
        with open(self.path, "rb") as log:
            log.seek(self.place)
            data = self.rest + log.read()
            self.place = log.tell()
        self.rest = data[1 - len(self.word):]  # the word may still be cut in two
        return data.count(self.word)


def release(run):
    """Repeats until one round went to the guest without a loss. OSError when that does not happen: then nobody knows which keys are down."""
    with socket.socket(socket.AF_UNIX) as line:
        line.settimeout(SECONDS)
        line.connect(run + "/stop.sock")
        with line.makefile("rw") as file:
            if not file.readline():
                raise OSError("QEMU closed the line")
            ask(file, {"execute": "qmp_capabilities"})
            losses = Losses(run)
            for _ in range(ROUNDS):
                losses.new()
                for command in commands():
                    ask(file, command)
                    time.sleep(PAUSE)
                if not losses.new():
                    return
                time.sleep(AGAIN)
    raise OSError("the guest does not take the releases")


if __name__ == "__main__":
    try:
        release(sys.argv[1])
    except (OSError, ValueError):
        sys.exit("desk: the keys of the guest could not be released")
