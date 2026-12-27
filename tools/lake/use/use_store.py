"""DuckDB reader/writer for tools/lake/use. Writes only person-free Parquet sums to LAKE/use."""

import collections
import os
import re

import lake_files
import use_batch
import use_days
import use_rules
from lake_files import PROGRAM, Stop, literal

MEMORY = "2GB"
USE_DIR = use_days.USE_DIR
MEASURE_DIR = use_days.MEASURE_DIR
DAY_RE = use_days.DAY_RE
RAW_FILE_RE = re.compile(r"(day\.parquet|part-[1-9][0-9]{0,2}-[0-9]{8}T[0-9]{6}-[1-9][0-9]{0,9}-[12]-[0-9]{1,20}-[0-9]{1,20}\.parquet)")
TABLES = use_days.TABLES

SCHEMAS = {
    "screens": (
        ("day", "VARCHAR"),
        ("version", "VARCHAR"),
        ("screen", "VARCHAR"),
        ("role", "VARCHAR"),
        ("status", "VARCHAR"),
        ("opens", "BIGINT"),
        ("sessions", "BIGINT"),
        ("people_at_most", "BIGINT"),
        ("tap_on_nothing", "BIGINT"),
        ("tap_beside", "BIGINT"),
        ("tap_without_reaction", "BIGINT"),
        ("tap_answered_late", "BIGINT"),
        ("tap_repeated", "BIGINT"),
        ("tap_opened_and_closed", "BIGINT"),
        ("forms_left", "BIGINT"),
        ("forms_begun", "BIGINT"),
        ("forms_finished", "BIGINT"),
    ),
    "elements": (
        ("day", "VARCHAR"),
        ("version", "VARCHAR"),
        ("screen", "VARCHAR"),
        ("element", "VARCHAR"),
        ("role", "VARCHAR"),
        ("status", "VARCHAR"),
        ("in_parts", "BOOLEAN"),
        ("opens", "BIGINT"),
        ("sessions", "BIGINT"),
        ("people_at_most", "BIGINT"),
        ("visible_count", "BIGINT"),
        ("visible_status", "VARCHAR"),
        ("used_count", "BIGINT"),
        ("used_people_at_most", "BIGINT"),
        ("used_status", "VARCHAR"),
        ("tap_on_nothing", "BIGINT"),
        ("tap_beside", "BIGINT"),
        ("tap_without_reaction", "BIGINT"),
        ("tap_answered_late", "BIGINT"),
        ("tap_repeated", "BIGINT"),
        ("tap_opened_and_closed", "BIGINT"),
        ("forms_left", "BIGINT"),
    ),
    "breakdowns": (
        ("day", "VARCHAR"),
        ("version", "VARCHAR"),
        ("dimension", "VARCHAR"),
        ("bucket", "VARCHAR"),
        ("status", "VARCHAR"),
        ("sessions", "BIGINT"),
        ("people_at_most", "BIGINT"),
    ),
    "paths": (
        ("day", "VARCHAR"),
        ("version", "VARCHAR"),
        ("length", "INTEGER"),
        ("path", "VARCHAR"),
        ("sessions", "BIGINT"),
        ("people_at_most", "BIGINT"),
    ),
}

ORDER_BY = {
    "screens": "day, version, screen, role",
    "elements": "day, version, screen, element, role",
    "breakdowns": "day, version, dimension, bucket",
    "paths": "day, version, length, path",
}

TROUBLE_CODE_NAME = dict(use_rules.TROUBLE_KINDS)


def raw_files_for(lake, kind, day_str):
    folder = os.path.join(lake, MEASURE_DIR, kind, day_str)
    if not os.path.isdir(folder):
        return []
    found = []
    with os.scandir(folder) as entries:
        for entry in sorted(entries, key=lambda item: item.name):
            if RAW_FILE_RE.fullmatch(entry.name) and entry.is_file(follow_symlinks=False):
                found.append(entry.path)
    return found


def available_raw_days(lake):
    days = set()
    for kind in ("visit", "seen", "trouble"):
        folder = os.path.join(lake, MEASURE_DIR, kind)
        if not os.path.isdir(folder):
            continue
        with os.scandir(folder) as entries:
            for entry in entries:
                if DAY_RE.fullmatch(entry.name) and entry.is_dir(follow_symlinks=False) and raw_files_for(lake, kind, entry.name):
                    days.add(entry.name)
    return sorted(days)


def existing_use_days(lake, program, table):
    return use_days.existing_use_days(lake, program, table)


def output_rel(program, table, day_str):
    return use_days.output_rel(program, table, day_str)


def _person_key(hub, start, visit, mark):
    if mark and mark != 0:
        return ("m", hub, start, mark)
    return ("v", hub, start, visit)


def _new_screen_stat():
    return {"opens": 0, "open_people": set(), "sessions": set(), "people": set(), "masked": False, "troubles": {}, "bare": {"troubles": {}}}


def _new_elem_stat():
    return {"vis_count": 0, "vis_people": set(), "used_count": 0, "used_people": set(), "sessions": set(), "people": set(), "masked": False, "troubles": {}}


def _bump_trouble(stat, kind_name, person):
    count, people = stat["troubles"].get(kind_name, (0, set()))
    people.add(person)
    stat["troubles"][kind_name] = (count + 1, people)


def _count_program_rows(connection, files, program):
    if not files:
        return 0
    query = "SELECT count(*) FROM read_parquet([%s]) WHERE program = %s" % (
        ", ".join(literal(path) for path in files),
        literal(program),
    )
    return int(connection.execute(query).fetchone()[0])


def _read_visits(connection, files, program):
    if not files:
        return {}
    query = (
        "SELECT hub, start, visit, version, phase, role, browser, mark, length_s, width_tens, height_tens, brand, number "
        "FROM read_parquet([%s]) WHERE program = %s ORDER BY hub, start, visit, phase, number"
        % (", ".join(literal(path) for path in files), literal(program))
    )
    visits = {}
    for hub, start, visit, version, phase, role, browser, mark, length_s, width_tens, height_tens, brand, _ in connection.execute(query).fetchall():
        key = (hub, start, visit)
        entry = visits.get(key)
        if entry is None:
            entry = {
                "version": version or "",
                "role": int(role),
                "browser": int(browser),
                "mark": int(mark),
                "length_s": int(length_s) if phase == 2 else None,
                "width_tens": int(width_tens),
                "height_tens": int(height_tens),
                "brand": brand or "",
                "has_begin": phase == 1,
            }
            visits[key] = entry
        elif phase == 1:
            entry["role"] = int(role)
            entry["browser"] = int(browser)
            entry["mark"] = int(mark)
            entry["width_tens"] = int(width_tens)
            entry["height_tens"] = int(height_tens)
            entry["brand"] = brand or ""
            entry["version"] = version or entry["version"]
            entry["has_begin"] = True
        elif phase == 2:
            entry["length_s"] = int(length_s)
    return visits


def _read_events(connection, seen_files, trouble_files, program):
    events = []
    if seen_files:
        query = (
            "SELECT hub, start, visit, version, place, what, screen, element, number "
            "FROM read_parquet([%s]) WHERE program = %s"
            % (", ".join(literal(path) for path in seen_files), literal(program))
        )
        for hub, start, visit, version, place, what, screen, element, number in connection.execute(query).fetchall():
            events.append((hub, start, visit, version or "", int(place), 0, int(what), screen or "", element or "", int(number)))
    if trouble_files:
        query = (
            "SELECT hub, start, visit, version, place, what, screen, element, number "
            "FROM read_parquet([%s]) WHERE program = %s"
            % (", ".join(literal(path) for path in trouble_files), literal(program))
        )
        for hub, start, visit, version, place, what, screen, element, number in connection.execute(query).fetchall():
            events.append((hub, start, visit, version or "", int(place), 1, int(what), screen or "", element or "", int(number)))
    events.sort(key=lambda item: (item[0], item[1], item[2], item[3], item[4], item[5], item[6], item[7], item[8], item[9]))
    return events


def _add_breakdown(store, version, dimension, bucket, session_key, person, has_guest, has_staff):
    entry = store[(version, dimension)].get(bucket)
    if entry is None:
        store[(version, dimension)][bucket] = [{session_key}, {person}, has_guest, has_staff]
    else:
        entry[0].add(session_key)
        entry[1].add(person)
        entry[2] = entry[2] or has_guest
        entry[3] = entry[3] or has_staff


def _is_missing_start(info):
    return info is None or (not info["has_begin"] and info["role"] == 0 and info["mark"] == 0)


def _aggregate_day(day_str, visits, prev_visits, events, config):
    use_days.merge_prev_visits(visits, prev_visits)
    screen_data = collections.defaultdict(lambda: collections.defaultdict(_new_screen_stat))
    elem_data = collections.defaultdict(lambda: collections.defaultdict(_new_elem_stat))
    breakdowns = collections.defaultdict(dict)
    path_steps = collections.defaultdict(list)
    versions = set()

    for (hub, start, visit), info in sorted(visits.items()):
        version = info["version"]
        versions.add(version)
        session_key = (hub, start, visit)
        person = _person_key(hub, start, visit, info["mark"])
        role = info["role"]
        has_guest = role == 0 or role in config.guests
        has_staff = role in config.staff or (_is_missing_start(info) and bool(config.staff))
        browser = use_rules.BROWSER_NAMES.get(info["browser"], "other")
        window = "%dx%d" % (info["width_tens"] * 10, info["height_tens"] * 10)
        brand = info["brand"] or "unknown"
        length = use_rules.length_bucket(info["length_s"])
        _add_breakdown(breakdowns, version, "length", length, session_key, person, has_guest, has_staff)
        _add_breakdown(breakdowns, version, "browser", browser, session_key, person, has_guest, has_staff)
        _add_breakdown(breakdowns, version, "window_size", window, session_key, person, has_guest, has_staff)
        _add_breakdown(breakdowns, version, "brand", brand, session_key, person, has_guest, has_staff)

    for hub, start, visit, version, _, source_rank, what, screen, element, _ in events:
        session_key = (hub, start, visit)
        info = visits.get(session_key)
        if info is None:
            info = prev_visits.get(session_key)
        missing_start = _is_missing_start(info)
        if info is None:
            role = 0
            mark = 0
        else:
            role = info["role"]
            mark = info["mark"]
            version = version or info["version"]
        versions.add(version)
        mask_missing = missing_start and bool(config.staff)
        person = _person_key(hub, start, visit, mark)
        s_stat = screen_data[(version, screen)][role]
        s_stat["sessions"].add(session_key)
        s_stat["people"].add(person)
        if mask_missing:
            s_stat["masked"] = True
        if source_rank == 0:
            if what == 1 and element == "":
                s_stat["opens"] += 1
                s_stat["open_people"].add(person)
            if element != "" and what in use_rules.SEEN_STEP_KIND:
                e_stat = elem_data[(version, screen, element)][role]
                e_stat["sessions"].add(session_key)
                e_stat["people"].add(person)
                if mask_missing:
                    e_stat["masked"] = True
                if what == 1:
                    e_stat["vis_count"] += 1
                    e_stat["vis_people"].add(person)
                elif what == 2:
                    e_stat["used_count"] += 1
                    e_stat["used_people"].add(person)
            step_kind = use_rules.SEEN_STEP_KIND.get(what, "unknown")
        else:
            kind_name = TROUBLE_CODE_NAME.get(what)
            if kind_name is not None:
                _bump_trouble(s_stat, kind_name, person)
                if element != "":
                    e_stat = elem_data[(version, screen, element)][role]
                    e_stat["sessions"].add(session_key)
                    e_stat["people"].add(person)
                    if mask_missing:
                        e_stat["masked"] = True
                    _bump_trouble(e_stat, kind_name, person)
                else:
                    _bump_trouble(s_stat["bare"], kind_name, person)
            step_kind = use_rules.TROUBLE_STEP_KIND.get(what, "unknown")
        path_steps[(version, session_key, role, person, mask_missing)].append((screen, element, step_kind))

    screens_out = []
    elements_out = []
    parts_screens = collections.defaultdict(set)
    for version in sorted(versions):
        parts_map = config.parts.get(version, {})
        for screen, element in parts_map:
            parts_screens[version].add(screen)
            if (version, screen) not in screen_data:
                screen_data[(version, screen)]
            if (version, screen, element) not in elem_data:
                elem_data[(version, screen, element)]

    screen_meta = {}
    for version, screen in sorted(screen_data):
        role_data = screen_data[(version, screen)]
        s_rows, rolled = use_rules.build_screen_rows(day_str, version, screen, role_data, config.limit, config.guests, config.staff)
        screens_out.extend(s_rows)
        screen_meta[(version, screen)] = (s_rows, rolled, role_data)

    built = collections.defaultdict(list)
    for version, screen, element in sorted(elem_data):
        s_rows, rolled, role_data = screen_meta[(version, screen)]
        in_parts = (screen, element) in config.parts.get(version, {})
        elem_by_role = elem_data[(version, screen, element)]
        rows = use_rules.build_element_rows(
            day_str,
            version,
            screen,
            element,
            in_parts,
            s_rows,
            rolled,
            role_data,
            elem_by_role,
            config.limit,
            config.guests,
            config.staff,
        )
        built[(version, screen)].append((element, rows, elem_by_role))
    for key, elements in built.items():
        s_rows, _, role_data = screen_meta[key]
        use_rules.hide_trouble_rest(s_rows, role_data, elements, config.limit, config.guests)
        for _, rows, _ in elements:
            elements_out.extend(rows)

    breakdowns_out = []
    for version, dimension in sorted(breakdowns):
        frozen = {name: (set(val[0]), set(val[1]), val[2], val[3]) for name, val in breakdowns[(version, dimension)].items()}
        breakdowns_out.extend(use_rules.build_breakdown_rows(day_str, version, dimension, frozen, config.limit))

    raw_paths_by_ver = collections.defaultdict(dict)
    for (version, session_key, role, person, mask_missing), steps in sorted(path_steps.items()):
        has_guest = role == 0 or role in config.guests
        has_staff = role in config.staff or mask_missing
        limit = min(len(steps), use_rules.MAX_PATH_STEPS)
        for length in range(1, limit + 1):
            prefix = tuple(steps[:length])
            entry = raw_paths_by_ver[version].get(prefix)
            if entry is None:
                raw_paths_by_ver[version][prefix] = [{session_key}, {person}, has_guest, has_staff]
            else:
                entry[0].add(session_key)
                entry[1].add(person)
                entry[2] = entry[2] or has_guest
                entry[3] = entry[3] or has_staff

    paths_out = []
    for version in sorted(raw_paths_by_ver):
        paths_out.extend(use_rules.suppress_paths(day_str, version, raw_paths_by_ver[version], config.limit))

    return {"screens": screens_out, "elements": elements_out, "breakdowns": breakdowns_out, "paths": paths_out}


def _proof(connection, query):
    return connection.execute("SELECT count(*), sum(hash(row_of)::HUGEINT) FROM (%s) AS row_of" % query).fetchone()


def _write_table(connection, batch, program, table, day_str, rows):
    schema = SCHEMAS[table]
    temp_name = "use_out_%s" % table
    ddl = ", ".join("%s %s" % (name, col_type) for name, col_type in schema)
    connection.execute("DROP TABLE IF EXISTS %s" % temp_name)
    connection.execute("CREATE TEMP TABLE %s (%s)" % (temp_name, ddl))
    if rows:
        cols = [name for name, _ in schema]
        placeholders = ", ".join("?" for _ in cols)
        tuples = [tuple(row[col] for col in cols) for row in rows]
        connection.executemany("INSERT INTO %s VALUES (%s)" % (temp_name, placeholders), tuples)
    query = "SELECT * FROM %s ORDER BY %s" % (temp_name, ORDER_BY[table])
    rel = output_rel(program, table, day_str)
    path = batch.new(rel)
    lake_files.write_parquet(connection, query, path)
    if _proof(connection, query) != _proof(connection, "SELECT * FROM read_parquet(%s)" % literal(path)):
        raise Stop(PROGRAM, "output %s reads back otherwise than it was written" % rel)
    connection.execute("DROP TABLE %s" % temp_name)


def build_day(lake, connection, day_str, config):
    program = config.program
    visit_files = raw_files_for(lake, "visit", day_str)
    seen_files = raw_files_for(lake, "seen", day_str)
    trouble_files = raw_files_for(lake, "trouble", day_str)
    prev_visit_files = raw_files_for(lake, "visit", use_days.prev_day_str(day_str))
    counts = {
        "visit": _count_program_rows(connection, visit_files, program),
        "seen": _count_program_rows(connection, seen_files, program),
        "trouble": _count_program_rows(connection, trouble_files, program),
        "prev_visit": _count_program_rows(connection, prev_visit_files, program),
    }
    new_manifest = use_days.make_manifest(counts)
    has_rows = any(new_manifest[key]["has"] for key in ("visit", "seen", "trouble"))
    if use_days.has_stored_day(lake, program, day_str):
        reason = use_days.day_keep_reason(use_days.read_manifest(lake, program, day_str), new_manifest)
        if reason:
            return False, reason, has_rows
    visits = _read_visits(connection, visit_files, program)
    prev_visits = _read_visits(connection, prev_visit_files, program)
    events = _read_events(connection, seen_files, trouble_files, program)
    tables = _aggregate_day(day_str, visits, prev_visits, events, config)
    batch = use_batch.Batch(lake)
    for table in TABLES:
        _write_table(connection, batch, program, table, day_str, tables[table])
    m_path = batch.new(use_days.manifest_rel(program, day_str))
    use_batch.write_text(m_path, use_days.format_manifest(new_manifest))
    batch.finish()
    return True, "", has_rows


def _filtered_files(lake, program, table, start_day, end_day):
    paths = []
    for day_str in existing_use_days(lake, program, table):
        if start_day and day_str < start_day:
            continue
        if end_day and day_str > end_day:
            continue
        paths.append(os.path.join(lake, output_rel(program, table, day_str)))
    return paths


def _read_list(files):
    return "read_parquet([%s])" % ", ".join(literal(path) for path in files)


def _people_summary(max_people, days_used, days_known, days_not_known, has_staff, days_without_number=0):
    if days_used == 0:
        if days_not_known == 0:
            return "nobody"
        return "not known on %d days" % days_not_known if days_known else "too few"
    if has_staff:
        return "staff"
    if max_people is None:
        return "too few"
    text = "at most %d on one day, on %d days" % (max_people, days_used)
    if days_without_number:
        text += ", without a number on %d of them" % days_without_number
    return text + ", not known on %d days" % days_not_known if days_not_known else text


def _max_people(max_people, days_used, days_not_known, has_staff):
    if days_used == 0:
        return None if days_not_known else 0
    return None if has_staff else max_people


def _hidden_days(source, keys):
    """Days without a number: under the limit for `all`; for one role also the days with an `all` row alone."""
    return (
        "per_day AS (SELECT %s, day, bool_or(role <> 'all') AS split, bool_or(status = 'too_few') AS few, "
        "bool_or(status = 'nobody') AS nobody FROM %s GROUP BY %s, day), "
        "hidden AS (SELECT %s, count(*) FILTER (WHERE few) AS few_days, "
        "count(*) FILTER (WHERE NOT split AND NOT nobody) AS rolled_days FROM per_day GROUP BY %s) "
        % (keys, source, keys, keys, keys)
    )


def report_screens(connection, lake, program, start_day, end_day):
    files = _filtered_files(lake, program, "screens", start_day, end_day)
    head = ["version", "screen", "role", "opens", "sessions", "max_day_people_at_most", "days_used", "days_not_known", "people_summary",
            "tap_on_nothing", "tap_beside", "tap_without_reaction", "tap_answered_late", "tap_repeated", "tap_opened_and_closed",
            "forms_left", "forms_begun", "forms_finished"]
    if not files:
        return head, []
    trouble_sums = ", ".join(
        "CASE WHEN bool_or(status = 'ok' AND %s IS NULL) THEN NULL ELSE sum(%s) END" % (col, col)
        for col in use_rules.TROUBLE_NAMES
    )
    query = (
        "WITH scr AS (SELECT * FROM %s), %s"
        "SELECT version, screen, role, "
        "CASE WHEN bool_or(status = 'ok' AND opens IS NULL) THEN NULL ELSE sum(opens) END AS opens, "
        "sum(sessions) AS sessions, "
        "max(people_at_most) AS max_day_people_at_most, "
        "count(*) FILTER (WHERE status = 'ok') AS days_used, "
        "count(*) FILTER (WHERE status <> 'too_few') AS days_known, "
        "any_value(CASE WHEN role = 'all' THEN few_days ELSE rolled_days END) AS days_not_known, "
        "bool_or(status = 'ok' AND people_at_most IS NULL) AS has_staff, "
        "%s "
        "FROM scr JOIN hidden USING (version, screen) GROUP BY version, screen, role ORDER BY version, screen, role"
        % (_read_list(files), _hidden_days("scr", "version, screen"), trouble_sums)
    )
    out = []
    for row in connection.execute(query).fetchall():
        version, screen, role, opens, sessions, max_p, days_used, days_known, not_known, has_staff = row[:10]
        troubles = [None if not_known else value for value in row[10:]]
        if not_known:
            opens, sessions = opens or None, sessions or None
        summary = _people_summary(max_p, days_used, days_known, not_known, has_staff)
        max_p = _max_people(max_p, days_used, not_known, has_staff)
        out.append([version, screen, role, opens, sessions, max_p, days_used, not_known, summary] + troubles + [None, None])
    return head, out


def _period_word(counted, few, rare, days_known, days_not_known, nothing):
    if counted:
        return "counted"
    if few:
        return "few people"
    if days_not_known:
        return "not_known" if days_known else "too_few"
    return "rare" if rare else nothing


def _staff_join(screen_files):
    own = "e.used_status = 'counted' AND e.used_people_at_most IS NULL"
    if not screen_files:
        return "", "", "(%s)" % own
    cte = (
        "scr AS (SELECT day, version, screen, role, (status = 'ok' AND people_at_most IS NULL) AS scr_staff FROM %s), "
        % _read_list(screen_files)
    )
    join = "LEFT JOIN scr ON scr.day = e.day AND scr.version = e.version AND scr.screen = e.screen AND scr.role = e.role "
    return cte, join, "COALESCE(scr.scr_staff, %s)" % own


def report_elements(connection, lake, program, start_day, end_day, current_version, config):
    files = _filtered_files(lake, program, "elements", start_day, end_day)
    head = ["version", "screen", "element", "role", "visible_status", "used_status", "visible_count", "used_count",
            "max_day_people_at_most", "days_used", "days_without_number", "days_not_known", "people_summary"]
    if not files:
        return head, []
    current_parts = config.parts.get(current_version) if current_version is not None else None
    staff_names = {str(role) for role in config.staff}
    cte, join_sql, staff_expr = _staff_join(_filtered_files(lake, program, "screens", start_day, end_day))
    query = (
        "WITH ele AS (SELECT * FROM %s), %s%s"
        "SELECT e.version, e.screen, e.element, e.role, "
        "bool_or(e.visible_status = 'counted') AS vis_counted, "
        "bool_or(e.visible_status = 'few people') AS vis_few, "
        "bool_or(e.visible_status = 'rare') AS vis_rare, "
        "bool_or(e.used_status = 'counted') AS used_counted, "
        "bool_or(e.used_status = 'few people') AS used_few, "
        "bool_or(e.used_status = 'rare') AS used_rare, "
        "sum(e.visible_count), "
        "sum(e.used_count), "
        "max(e.used_people_at_most) FILTER (WHERE e.used_status = 'counted') AS max_day_used, "
        "count(*) FILTER (WHERE e.used_status IN ('counted', 'few people', 'rare')) AS days_used, "
        "count(*) FILTER (WHERE e.used_status IN ('few people', 'rare')) AS days_without_number, "
        "count(*) FILTER (WHERE e.status <> 'too_few') AS days_known, "
        "any_value(CASE WHEN e.role = 'all' THEN h.few_days ELSE h.rolled_days END) AS days_not_known, "
        "bool_or(%s) AS has_staff "
        "FROM ele AS e JOIN hidden AS h ON h.version = e.version AND h.screen = e.screen AND h.element = e.element "
        "%sGROUP BY e.version, e.screen, e.element, e.role ORDER BY e.version, e.screen, e.element, e.role"
        % (_read_list(files), cte, _hidden_days("ele", "version, screen, element"), staff_expr, join_sql)
    )
    out = []
    for row in connection.execute(query).fetchall():
        version, screen, element, role = row[:4]
        vis_counted, vis_few, vis_rare, used_counted, used_few, used_rare = row[4:10]
        vis_count, used_count, max_used, days_used, no_number, days_known, not_known, has_staff = row[10:]
        has_staff = bool(has_staff) or (role in staff_names)
        if not_known or vis_few or vis_rare:
            vis_count = None
        if not_known or used_few or used_rare:
            used_count = None
        vis_status = _period_word(vis_counted, vis_few, vis_rare, days_known, not_known, "never_visible")
        used_status = _period_word(used_counted, used_few, used_rare, days_known, not_known, "none")
        summary = _people_summary(max_used, days_used, days_known, not_known, has_staff, no_number)
        if current_parts is not None and version != current_version and (screen, element) not in current_parts:
            vis_status = used_status = summary = "gone"
        max_used = _max_people(max_used, days_used, not_known, has_staff)
        out.append([version, screen, element, role, vis_status, used_status, vis_count, used_count, max_used, days_used, no_number, not_known, summary])
    return head, out


def report_breakdowns(connection, lake, program, start_day, end_day):
    files = _filtered_files(lake, program, "breakdowns", start_day, end_day)
    head = ["version", "dimension", "bucket", "sessions", "max_day_people_at_most", "days_used", "days_not_known", "people_summary"]
    if not files:
        return head, []
    query = (
        "WITH bre AS (SELECT *, bool_or(bucket IN ('all', 'other')) OVER (PARTITION BY version, dimension, day) AS folded FROM %s), "
        "total AS (SELECT version, dimension, count(DISTINCT day) AS all_days, "
        "count(DISTINCT day) FILTER (WHERE folded) AS folded_days FROM bre GROUP BY version, dimension) "
        "SELECT version, dimension, bucket, sum(sessions), max(people_at_most), "
        "count(*) FILTER (WHERE status = 'ok') AS days_used, "
        "any_value(CASE WHEN bucket = 'all' THEN all_days ELSE folded_days END) "
        "- count(*) FILTER (WHERE status = 'ok' AND folded) AS days_not_known, "
        "bool_or(status = 'ok' AND people_at_most IS NULL) "
        "FROM bre JOIN total USING (version, dimension) GROUP BY version, dimension, bucket ORDER BY version, dimension, bucket"
        % _read_list(files)
    )
    out = []
    for version, dimension, bucket, sessions, max_p, days_used, not_known, has_staff in connection.execute(query).fetchall():
        summary = _people_summary(max_p, days_used, days_used, not_known, has_staff)
        out.append([version, dimension, bucket, sessions, _max_people(max_p, days_used, not_known, has_staff), days_used, not_known, summary])
    return head, out


def report_paths(connection, lake, program, start_day, end_day):
    files = _filtered_files(lake, program, "paths", start_day, end_day)
    head = ["version", "length", "path", "sessions", "max_day_people_at_most", "days_used", "days_not_known", "people_summary"]
    if not files:
        return head, []
    version_days = "SELECT version, day FROM pat"
    screen_files = _filtered_files(lake, program, "screens", start_day, end_day)
    if screen_files:
        version_days += " UNION SELECT version, day FROM %s WHERE status <> 'nobody'" % _read_list(screen_files)
    breakdown_files = _filtered_files(lake, program, "breakdowns", start_day, end_day)
    if breakdown_files:
        version_days += " UNION SELECT version, day FROM %s" % _read_list(breakdown_files)
    query = (
        "WITH pat AS (SELECT * FROM %s), "
        "total AS (SELECT version, count(DISTINCT day) AS all_days FROM (%s) GROUP BY version) "
        "SELECT version, length, path, sum(sessions), max(people_at_most), "
        "count(*) AS days_used, any_value(all_days) - count(*) AS days_not_known, bool_or(people_at_most IS NULL) "
        "FROM pat JOIN total USING (version) GROUP BY version, length, path ORDER BY version, length, path"
        % (_read_list(files), version_days)
    )
    out = []
    for version, length, path_text, sessions, max_p, days_used, not_known, has_staff in connection.execute(query).fetchall():
        summary = _people_summary(max_p, days_used, days_used, not_known, has_staff)
        out.append([version, length, path_text, sessions, _max_people(max_p, days_used, not_known, has_staff), days_used, not_known, summary])
    return head, out
