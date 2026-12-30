"""Pure R15 privacy suppression, element classification and path residual rules."""

DEFAULT_LIMIT = 5
MAX_PATH_STEPS = 8

TROUBLE_KINDS = (
    (1, "tap_on_nothing"),
    (2, "tap_beside"),
    (3, "tap_without_reaction"),
    (4, "tap_answered_late"),
    (5, "tap_repeated"),
    (6, "tap_opened_and_closed"),
    (7, "forms_left"),
)
TROUBLE_NAMES = tuple(name for _, name in TROUBLE_KINDS)
TROUBLE_STEP_KIND = {
    1: "tap_on_nothing",
    2: "tap_beside",
    3: "tap_without_reaction",
    4: "tap_answered_late",
    5: "tap_repeated",
    6: "tap_opened_and_closed",
    7: "form_left",
}
SEEN_STEP_KIND = {1: "visible", 2: "used"}
BROWSER_NAMES = {
    0: "other",
    1: "chrome",
    2: "edge",
    3: "firefox",
    4: "safari",
    5: "samsung",
    6: "none",
}


def limit_for_roles(roles, app_limit, guest_roles):
    if any(role == 0 or role in guest_roles for role in roles):
        return max(DEFAULT_LIMIT, app_limit)
    return app_limit


def length_bucket(length_s):
    if length_s is None:
        return "unknown"
    if length_s < 10:
        return "0-9"
    if length_s < 30:
        return "10-29"
    if length_s < 60:
        return "30-59"
    if length_s < 300:
        return "60-299"
    if length_s < 900:
        return "300-899"
    if length_s < 1800:
        return "900-1799"
    if length_s < 3600:
        return "1800-3599"
    return "3600+"


def classify_used(used_count, used_people, screen_opens, limit):
    if used_count == 0 or used_people == 0:
        return "none"
    if used_people >= limit:
        return "counted"
    if screen_opens is not None and screen_opens > 0 and used_count * 100 <= screen_opens:
        return "rare"
    return "few people"


def classify_visible(vis_count, vis_people, screen_opens, limit):
    if vis_count == 0 or vis_people == 0:
        return "never_visible"
    if vis_people >= limit:
        return "counted"
    if screen_opens is not None and screen_opens > 0 and vis_count * 100 <= screen_opens:
        return "rare"
    return "few people"


def _suppressed_trouble(troubles, limit):
    result = {}
    for name in TROUBLE_NAMES:
        count, people = troubles.get(name, (0, set()))
        if count == 0:
            result[name] = 0
        elif len(people) >= limit:
            result[name] = count
        else:
            result[name] = None
    return result


def _merge_troubles(stats):
    merged = {name: [0, set()] for name in TROUBLE_NAMES}
    for stat in stats:
        for name, (count, people) in stat["troubles"].items():
            merged[name][0] += count
            merged[name][1].update(people)
    return {name: (count, people) for name, (count, people) in merged.items()}


def _suppressed_opens(opens, open_people, limit):
    if opens == 0:
        return 0
    return opens if len(open_people) >= limit else None


def _merge_screen_stats(stats):
    opens = sum(stat["opens"] for stat in stats)
    open_people = set().union(*(stat["open_people"] for stat in stats)) if stats else set()
    sessions = set().union(*(stat["sessions"] for stat in stats)) if stats else set()
    people = set().union(*(stat["people"] for stat in stats)) if stats else set()
    masked = any(stat.get("masked", False) for stat in stats)
    return {
        "opens": opens,
        "open_people": open_people,
        "sessions": sessions,
        "people": people,
        "masked": masked,
        "troubles": _merge_troubles(stats),
    }


def _empty_screen_row(day, version, screen, role, status):
    row = {
        "day": day,
        "version": version,
        "screen": screen,
        "role": role,
        "status": status,
        "opens": None,
        "sessions": None,
        "people_at_most": None,
        "forms_begun": None,
        "forms_finished": None,
    }
    for name in TROUBLE_NAMES:
        row[name] = None
    return row


def _nobody_screen_row(day, version, screen):
    row = _empty_screen_row(day, version, screen, "all", "nobody")
    row.update({"opens": 0, "sessions": 0, "people_at_most": 0})
    row.update({name: 0 for name in TROUBLE_NAMES})
    return row


def _make_screen_row(day, version, screen, role, stat, limit, has_staff):
    row = _empty_screen_row(day, version, screen, role, "ok")
    row["opens"] = _suppressed_opens(stat["opens"], stat["open_people"], limit)
    row["sessions"] = len(stat["sessions"])
    row["people_at_most"] = None if has_staff else len(stat["people"])
    row.update(_suppressed_trouble(stat["troubles"], limit))
    return row


def _screen_has_small(stat, limit):
    if len(stat["people"]) < limit:
        return True
    if 0 < len(stat["open_people"]) < limit:
        return True
    return any(0 < len(people) < limit for count, people in stat["troubles"].values() if count > 0)


def _sets_have_small_diff(sets, limit):
    if len(sets) < 2:
        return False
    total = len(set().union(*sets))
    if total == 0:
        return False
    sum_sizes = sum(len(group) for group in sets)
    if 0 < sum_sizes - total < limit:
        return True
    for index, group in enumerate(sets):
        if 0 < total - len(group) < limit:
            return True
        if 0 < total - (sum_sizes - len(group)) < limit:
            return True
        if len(sets) > 2:
            others = set().union(*(sets[other] for other in range(len(sets)) if other != index))
            if 0 < total - len(others) < limit:
                return True
    return False


def build_screen_rows(day, version, screen, role_data, app_limit, guest_roles, staff_roles):
    """Return (rows, rolled_up). Strict roll-up prevents all - role and overlap differencing."""
    if not role_data:
        return [_nobody_screen_row(day, version, screen)], True
    roles = sorted(role_data)
    all_stat = _merge_screen_stats([role_data[role] for role in roles])
    all_limit = limit_for_roles(roles, app_limit, guest_roles)
    if len(all_stat["people"]) < all_limit:
        return [_empty_screen_row(day, version, screen, "all", "too_few")], True
    has_small = any(_screen_has_small(role_data[role], limit_for_roles([role], app_limit, guest_roles)) for role in roles)
    has_overlap_leak = (
        _sets_have_small_diff([role_data[role]["people"] for role in roles], all_limit)
        or _sets_have_small_diff([role_data[role]["open_people"] for role in roles], all_limit)
    )
    any_staff = any(role in staff_roles or role_data[role].get("masked", False) for role in roles)
    if len(roles) > 1 and (has_small or has_overlap_leak):
        return [_make_screen_row(day, version, screen, "all", all_stat, all_limit, any_staff)], True
    rows = []
    for role in roles:
        role_limit = limit_for_roles([role], app_limit, guest_roles)
        role_masked = role in staff_roles or role_data[role].get("masked", False)
        rows.append(_make_screen_row(day, version, screen, str(role), role_data[role], role_limit, role_masked))
    rows.append(_make_screen_row(day, version, screen, "all", all_stat, all_limit, any_staff))
    return rows, False


def _merge_elem_stats(stats):
    vis_count = sum(stat["vis_count"] for stat in stats)
    vis_people = set().union(*(stat["vis_people"] for stat in stats)) if stats else set()
    used_count = sum(stat["used_count"] for stat in stats)
    used_people = set().union(*(stat["used_people"] for stat in stats)) if stats else set()
    sessions = set().union(*(stat["sessions"] for stat in stats)) if stats else set()
    people = set().union(*(stat["people"] for stat in stats)) if stats else set()
    masked = any(stat.get("masked", False) for stat in stats)
    return {
        "vis_count": vis_count,
        "vis_people": vis_people,
        "used_count": used_count,
        "used_people": used_people,
        "sessions": sessions,
        "people": people,
        "masked": masked,
        "troubles": _merge_troubles(stats),
    }


def _empty_elem_row(day, version, screen, element, role, in_parts):
    row = {
        "day": day,
        "version": version,
        "screen": screen,
        "element": element,
        "role": role,
        "status": "too_few",
        "in_parts": in_parts,
        "opens": None,
        "sessions": None,
        "people_at_most": None,
        "visible_count": None,
        "visible_status": "too_few",
        "used_count": None,
        "used_people_at_most": None,
        "used_status": "too_few",
    }
    for name in TROUBLE_NAMES:
        row[name] = None
    return row


def _nobody_elem_row(day, version, screen, element, in_parts):
    row = _empty_elem_row(day, version, screen, element, "all", in_parts)
    row.update({"status": "nobody", "visible_status": "never_visible", "used_status": "none"})
    row.update({name: 0 for name in ("opens", "sessions", "people_at_most", "visible_count", "used_count", "used_people_at_most")})
    row.update({name: 0 for name in TROUBLE_NAMES})
    return row


def _used_people_shown(used_status, used_people, has_staff):
    if used_status == "none":
        return 0
    return None if (has_staff or used_status != "counted") else len(used_people)


def _make_elem_row(day, version, screen, element, role, in_parts, stat, screen_opens, limit, has_staff):
    vis_status = classify_visible(stat["vis_count"], len(stat["vis_people"]), screen_opens, limit)
    used_status = classify_used(stat["used_count"], len(stat["used_people"]), screen_opens, limit)
    elem_people = len(stat["people"])
    elem_sessions = len(stat["sessions"])
    row = {
        "day": day,
        "version": version,
        "screen": screen,
        "element": element,
        "role": role,
        "status": "ok",
        "in_parts": in_parts,
        "opens": screen_opens,
        "sessions": elem_sessions if (elem_sessions == 0 or elem_people >= limit) else None,
        "people_at_most": None if (has_staff or (0 < elem_people < limit)) else elem_people,
        "visible_count": 0 if vis_status == "never_visible" else (stat["vis_count"] if vis_status == "counted" else None),
        "visible_status": vis_status,
        "used_count": 0 if used_status == "none" else (stat["used_count"] if used_status == "counted" else None),
        "used_people_at_most": _used_people_shown(used_status, stat["used_people"], has_staff),
        "used_status": used_status,
    }
    row.update(_suppressed_trouble(stat["troubles"], limit))
    return row


def _elem_has_small(stat, limit):
    if 0 < len(stat["people"]) < limit:
        return True
    if 0 < len(stat["vis_people"]) < limit:
        return True
    if 0 < len(stat["used_people"]) < limit:
        return True
    return any(0 < len(people) < limit for count, people in stat["troubles"].values() if count > 0)


def build_element_rows(day, version, screen, element, in_parts, screen_rows, screen_rolled, screen_role_data, elem_by_role, app_limit, guest_roles, staff_roles):
    """Build element rows matching screen suppression and preventing element role differencing."""
    if screen_rows[0]["status"] == "too_few":
        return [_empty_elem_row(day, version, screen, element, "all", in_parts)]
    if screen_rows[0]["status"] == "nobody":
        return [_nobody_elem_row(day, version, screen, element, in_parts)]
    roles = sorted(screen_role_data)
    all_limit = limit_for_roles(roles, app_limit, guest_roles)
    screen_by_role = {row["role"]: row for row in screen_rows}
    all_opens = screen_by_role["all"]["opens"]
    all_stat = _merge_elem_stats([elem_by_role[role] for role in elem_by_role])
    any_staff = any(role in staff_roles or screen_role_data[role].get("masked", False) for role in roles)
    if screen_rolled:
        return [_make_elem_row(day, version, screen, element, "all", in_parts, all_stat, all_opens, all_limit, any_staff)]
    if len(roles) > 1 and any(_elem_has_small(elem_by_role[role], limit_for_roles([role], app_limit, guest_roles)) for role in elem_by_role):
        return [_make_elem_row(day, version, screen, element, "all", in_parts, all_stat, all_opens, all_limit, any_staff)]
    elem_stats = [elem_by_role[role] for role in elem_by_role]
    if any(
        _sets_have_small_diff([stat[field] for stat in elem_stats], all_limit)
        for field in ("people", "vis_people", "used_people")
    ):
        return [_make_elem_row(day, version, screen, element, "all", in_parts, all_stat, all_opens, all_limit, any_staff)]
    rows = []
    for role in roles:
        role_limit = limit_for_roles([role], app_limit, guest_roles)
        stat = elem_by_role.get(role) or _merge_elem_stats([])
        role_masked = role in staff_roles or stat.get("masked", False)
        role_opens = screen_by_role[str(role)]["opens"]
        rows.append(_make_elem_row(day, version, screen, element, str(role), in_parts, stat, role_opens, role_limit, role_masked))
    rows.append(_make_elem_row(day, version, screen, element, "all", in_parts, all_stat, all_opens, all_limit, any_staff))
    return rows


def _trouble_people(stat_by_role, roles, name):
    people = set()
    for role in roles:
        if role in stat_by_role:
            people.update(stat_by_role[role]["troubles"].get(name, (0, ()))[1])
    return people


def _hide_small_rest(name, label, roles, limit, elements):
    rest = set()
    shown = []
    for element, rows, stat_by_role in elements:
        people = _trouble_people(stat_by_role, roles, name)
        row = next((item for item in rows if item["role"] == label), None)
        if row is None or row[name] is None:
            rest.update(people)
        elif people:
            shown.append((len(people), row[name], element, people, rows))
    shown.sort(key=lambda item: item[:3], reverse=True)
    changed = False
    while shown and 0 < len(rest) < limit:
        _, _, _, people, rows = shown.pop()
        for row in rows:
            if label == "all" or row["role"] != "all":
                row[name] = None
        rest.update(people)
        changed = True
    return changed


def hide_trouble_rest(screen_rows, screen_role_data, elements, app_limit, guest_roles):
    """Hide next smallest elements until `screen - shown elements` comes from nobody or enough people.

    `elements` is a list of (element, rows, elem_by_role); the rows are changed in place."""
    if screen_rows[0]["status"] != "ok":
        return
    roles = sorted(screen_role_data)
    all_limit = limit_for_roles(roles, app_limit, guest_roles)
    without_element = {role: stat["bare"] for role, stat in screen_role_data.items() if "bare" in stat}
    parts = [("", [], without_element)] + list(elements)
    split_roles = roles if len(roles) > 1 and len(screen_rows) > 1 else []
    for name in TROUBLE_NAMES:
        _hide_small_rest(name, "all", roles, all_limit, parts)
        while any([
            _hide_small_rest(name, str(role), [role], limit_for_roles([role], app_limit, guest_roles), parts)
            for role in split_roles
        ]):
            pass


def _combine_buckets(items):
    sessions = set()
    people = set()
    has_guest = False
    has_staff = False
    for b_sessions, b_people, b_guest, b_staff in items:
        sessions.update(b_sessions)
        people.update(b_people)
        has_guest = has_guest or b_guest
        has_staff = has_staff or b_staff
    return sessions, people, has_guest, has_staff


def build_breakdown_rows(day, version, dimension, buckets, app_limit):
    """Fold small buckets into `other` with complementary suppression so `other` never leaks < K."""
    if not buckets:
        return []
    all_sessions, all_people, all_guest, all_staff = _combine_buckets(buckets.values())
    all_limit = max(DEFAULT_LIMIT, app_limit) if all_guest else app_limit
    if len(all_people) < all_limit:
        return [{"day": day, "version": version, "dimension": dimension, "bucket": "all", "status": "too_few", "sessions": None, "people_at_most": None}]
    kept = {}
    folded = []
    for name, info in sorted(buckets.items()):
        b_limit = max(DEFAULT_LIMIT, app_limit) if info[2] else app_limit
        if name == "other" or name == "all" or len(info[1]) < b_limit:
            folded.append(info)
        else:
            kept[name] = info
    while folded and kept:
        _, fold_people, fold_guest, _ = _combine_buckets(folded)
        fold_limit = max(DEFAULT_LIMIT, app_limit) if fold_guest else app_limit
        if len(fold_people) >= fold_limit:
            break
        smallest = min(kept, key=lambda name: (len(kept[name][1]), len(kept[name][0]), name))
        folded.append(kept.pop(smallest))
    if not kept:
        return [{
            "day": day,
            "version": version,
            "dimension": dimension,
            "bucket": "all",
            "status": "ok",
            "sessions": len(all_sessions),
            "people_at_most": None if all_staff else len(all_people),
        }]
    rows = []
    for name in sorted(kept):
        b_sessions, b_people, _, _ = kept[name]
        rows.append({
            "day": day,
            "version": version,
            "dimension": dimension,
            "bucket": name,
            "status": "ok",
            "sessions": len(b_sessions),
            "people_at_most": None if all_staff else len(b_people),
        })
    if folded:
        f_sessions, f_people, _, _ = _combine_buckets(folded)
        rows.append({
            "day": day,
            "version": version,
            "dimension": dimension,
            "bucket": "other",
            "status": "ok",
            "sessions": len(f_sessions),
            "people_at_most": None if all_staff else len(f_people),
        })
    return rows


def _escape_step_part(text):
    return text.replace("\\", "\\\\").replace("|", "\\|").replace(">", "\\>")


def format_path(steps):
    return " > ".join("%s|%s|%s" % (_escape_step_part(screen), _escape_step_part(element), kind) for screen, element, kind in steps)


def _drop_subtree(prefix, kept, children_of):
    stack = [prefix]
    while stack:
        node = stack.pop()
        if node in kept:
            del kept[node]
        for child in children_of.pop(node, ()):
            stack.append(child)


def suppress_paths(day, version, raw_paths, app_limit):
    """Filter paths by session/person thresholds and drop smallest children to block parent - children leaks."""
    kept = {}
    for prefix in sorted(raw_paths, key=lambda item: (len(item), item)):
        if len(prefix) == 0 or len(prefix) > MAX_PATH_STEPS:
            continue
        if len(prefix) > 1 and prefix[:-1] not in kept:
            continue
        sessions, people, has_guest, has_staff = raw_paths[prefix]
        limit = max(DEFAULT_LIMIT, app_limit) if has_guest else app_limit
        if len(sessions) >= limit and len(people) >= limit:
            kept[prefix] = (len(sessions), len(people), limit, has_staff)
    children_of = {}
    for prefix in kept:
        if len(prefix) > 1:
            children_of.setdefault(prefix[:-1], []).append(prefix)
    staff_masked = set()
    for prefix in sorted(kept, key=lambda item: (len(item), item)):
        if kept[prefix][3] or (len(prefix) > 1 and prefix[:-1] in staff_masked):
            staff_masked.add(prefix)
    for length in range(MAX_PATH_STEPS - 1, 0, -1):
        parents = [prefix for prefix in list(kept) if len(prefix) == length]
        for parent in sorted(parents):
            if parent not in kept:
                continue
            parent_sessions, parent_people, parent_limit, _ = kept[parent]
            parent_staff = parent in staff_masked
            while True:
                children = [child for child in children_of.get(parent, ()) if child in kept]
                if not children:
                    break
                session_residual = parent_sessions - sum(kept[child][0] for child in children)
                session_ok = session_residual == 0 or session_residual >= parent_limit
                people_residual = parent_people - sum(kept[child][1] for child in children)
                people_ok = parent_staff or (
                    not (0 < people_residual < parent_limit)
                    and all(not (0 < parent_people - kept[child][1] < parent_limit) for child in children)
                )
                if session_ok and people_ok:
                    break
                smallest = min(children, key=lambda child: (kept[child][0], kept[child][1], child))
                _drop_subtree(smallest, kept, children_of)
    rows = []
    for prefix in sorted(kept, key=lambda item: (len(item), item)):
        sessions_count, people_count, _, _ = kept[prefix]
        rows.append({
            "day": day,
            "version": version,
            "length": len(prefix),
            "path": format_path(prefix),
            "sessions": sessions_count,
            "people_at_most": None if prefix in staff_masked else people_count,
        })
    return rows
