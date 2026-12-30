"""Program-scoped paths, previous-day visit merge, import check and day source records."""

import datetime
import json
import os
import re

from lake_files import BUSY, Stop

USE_DIR = "use"
MEASURE_DIR = "measure"
MANIFEST_DIR = "days"
DAY_RE = re.compile(r"[0-9]{4}-[0-9]{2}-[0-9]{2}")
PROGRAM_RE = re.compile(r"[a-z0-9_-]{1,64}")
TABLES = ("screens", "elements", "breakdowns", "paths")
SOURCE_LABELS = (
    ("visit", "visit"),
    ("seen", "seen"),
    ("trouble", "trouble"),
    ("prev_visit", "visit of the day before"),
)
SOURCE_KEYS = tuple(key for key, _ in SOURCE_LABELS)


def valid_program(text):
    return bool(PROGRAM_RE.fullmatch(text)) and text != "batch"


def prev_day_str(day_str):
    return (datetime.date.fromisoformat(day_str) - datetime.timedelta(days=1)).isoformat()


def output_rel(program, table, day_str):
    return "%s/%s/%s/%s.parquet" % (USE_DIR, program, table, day_str)


def manifest_rel(program, day_str):
    return "%s/%s/%s/%s.json" % (USE_DIR, program, MANIFEST_DIR, day_str)


def _scan_days(folder, suffix):
    if not os.path.isdir(folder):
        return []
    days = []
    cut = len(suffix)
    with os.scandir(folder) as entries:
        for entry in sorted(entries, key=lambda item: item.name):
            if entry.is_file(follow_symlinks=False) and entry.name.endswith(suffix) and DAY_RE.fullmatch(entry.name[:-cut]):
                days.append(entry.name[:-cut])
    return days


def existing_use_days(lake, program, table):
    return _scan_days(os.path.join(lake, USE_DIR, program, table), ".parquet")


def existing_manifest_days(lake, program):
    return _scan_days(os.path.join(lake, USE_DIR, program, MANIFEST_DIR), ".json")


def has_stored_day(lake, program, day_str):
    rels = [output_rel(program, table, day_str) for table in TABLES] + [manifest_rel(program, day_str)]
    return any(os.path.exists(os.path.join(lake, rel)) for rel in rels)


def old_use_paths(lake, program, keep_days, now_s, is_expired):
    days = set()
    for table in TABLES:
        for day_str in existing_use_days(lake, program, table):
            if is_expired(day_str, keep_days, now_s):
                days.add(day_str)
    for day_str in existing_manifest_days(lake, program):
        if is_expired(day_str, keep_days, now_s):
            days.add(day_str)
    old_days = sorted(days)
    rels = []
    for old_day in old_days:
        for table in TABLES:
            rel = output_rel(program, table, old_day)
            if os.path.exists(os.path.join(lake, rel)):
                rels.append(rel)
        m_rel = manifest_rel(program, old_day)
        if os.path.exists(os.path.join(lake, m_rel)):
            rels.append(m_rel)
    return old_days, rels


def check_import_clean(lake):
    if os.path.lexists(os.path.join(lake, MEASURE_DIR, "batch")):
        raise Stop(BUSY, "an import was cut off; run it first")


def make_manifest(counts):
    return {key: {"has": counts[key] > 0, "hundreds": counts[key] // 100} for key in SOURCE_KEYS}


def format_manifest(manifest):
    return json.dumps(manifest, sort_keys=True) + "\n"


def _valid_manifest(data):
    if not isinstance(data, dict):
        return False
    for key in SOURCE_KEYS:
        item = data.get(key)
        if not isinstance(item, dict):
            return False
        if not isinstance(item.get("has"), bool):
            return False
        hundreds = item.get("hundreds")
        if type(hundreds) is not int or hundreds < 0:
            return False
    return True


def read_manifest(lake, program, day_str):
    path = os.path.join(lake, manifest_rel(program, day_str))
    try:
        with open(path, encoding="utf-8") as stream:
            data = json.load(stream)
    except (OSError, ValueError):
        return None
    return data if _valid_manifest(data) else None


def day_keep_reason(old_manifest, new_manifest):
    if old_manifest is None:
        return "no source record"
    reasons = []
    for key, label in SOURCE_LABELS:
        old_item = old_manifest[key]
        new_item = new_manifest[key]
        if old_item["has"] and not new_item["has"]:
            reasons.append("%s is gone" % label)
        elif new_item["hundreds"] < old_item["hundreds"]:
            reasons.append("%s has fewer rows" % label)
    return ", ".join(reasons)


def merge_prev_visits(visits, prev_visits):
    for key, entry in visits.items():
        if not entry["has_begin"] and entry["role"] == 0 and entry["mark"] == 0 and key in prev_visits:
            prev = prev_visits[key]
            entry["role"] = prev["role"]
            entry["mark"] = prev["mark"]
            entry["has_begin"] = prev["has_begin"]
            if not entry["version"]:
                entry["version"] = prev["version"]
