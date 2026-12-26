"""The columns that `measureprint` prints for each kind, and their types in the lake."""

HEAD = ("start", "writer", "number", "time_us", "machine", "program", "version")
TEXTS = {"program", "version", "screen", "element", "brand", "name"}
LARGE = {"start", "number", "seq", "work_us", "wait_us", "longest_us", "press_session", "connection", "line", "visit", "mark", "cases", "total",
         "dropped", "records"}
FIGURES = tuple("""
cpu_size cpu_ours cpu_others cpu_free cpu_ours_limit cpu_ours_held mem_size mem_ours mem_others mem_free mem_ours_limit mem_cache
mem_tmpfs mem_tmpfs_ours swap_size swap_ours swap_others swap_free cpu_wait cpu_wait_ours mem_wait mem_wait_ours io_wait
io_wait_ours read_ops read_ops_ours write_ops write_ops_ours read_kib read_kib_ours write_kib write_kib_ours net_size_kib
net_in_kib net_out_kib cpu_heat self_cpu_us lost bent disk0_size_kib disk0_free_kib disk0_busy disk0_write_wait_us disk0_read_kib
disk0_write_kib disk0_heat disk1_size_kib disk1_free_kib disk1_busy disk1_write_wait_us disk1_read_kib disk1_write_kib disk1_heat
""".split())
COUNTS = ("lost", "bent")
FIELDS = {
    "source": ("source", "clock_us"),
    "machine": ("source", "span_ms", "seen", "fold") + FIGURES,
    "step": ("source", "system", "kind", "seq", "begin_us", "work_us", "wait_us", "longest_us", "steps", "records", "refused"),
    "wire": ("source", "press_number", "press_session", "connection", "line", "at_us", "system", "way"),
    "tap": ("source", "press_number", "press_session", "reacted_us", "sent_us", "answered_us", "drawn_us", "result", "screen", "element"),
    "visit": ("source", "phase", "role", "platform", "browser", "visit", "mark", "length_s", "browser_version", "width_tens", "height_tens", "brand"),
    "seen": ("source", "place", "visit", "what", "screen", "element"),
    "trouble": ("source", "place", "visit", "what", "screen", "element", "touched"),
    "count": ("source", "span_ms", "cases", "total", "name"),
    "lost": ("source", "stage", "dropped", "total"),
    "closed": ("source", "records"),
}


def columns_of(kind):
    return HEAD + FIELDS[kind]


def type_of(column):
    """What is not named above fits into 63 bits with a sign; a value that does not fit stops the run instead of being bent."""
    return "VARCHAR" if column in TEXTS else "UBIGINT" if column in LARGE else "BIGINT"
