# Waits for the power button (stop.sh presses it), then asks Chrome to close. Runs as root in the guest.
import glob, os, select, signal, struct, time

EVENT = struct.Struct("llHHi")
KEY, POWER = 1, 116


def buttons():
    for path in glob.glob("/sys/class/input/event*"):
        with open(path + "/device/name") as name:
            if "Power Button" in name.read():
                yield os.open("/dev/input/" + os.path.basename(path), os.O_RDONLY)


def wait_for_press(handles):
    while True:
        for handle in select.select(handles, [], [])[0]:
            _, _, kind, code, value = EVENT.unpack(os.read(handle, EVENT.size))
            if (kind, code, value) == (KEY, POWER, 1):
                return


def browser():
    try:
        with open("/run/user/1500/chrome.pid") as file:
            pid = int(file.read())
            return pid if pid > 1 else None  # the user desk wrote it, and this program is root
    except (OSError, ValueError):
        return None


wait_for_press(list(buttons()))
print("desk: closing Chrome", flush=True)
open("/run/desk/stop", "w").close()
pid = browser()
for how, seconds in ((signal.SIGTERM, 12), (signal.SIGKILL, 2)):
    try:
        os.kill(pid or 0x7FFFFFF, how)
        limit = time.monotonic() + seconds
        while time.monotonic() < limit:
            os.kill(pid, 0)
            time.sleep(0.1)
    except ProcessLookupError:
        break
