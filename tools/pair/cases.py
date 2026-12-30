"""The requests of pair.py: name, method, parameters. WRITES are asked once and first, the others read what the made-up events of tools/e2e/seeds and
those two hold. The caller has no verified sign-in, so both refuse what only a signed-in person may see: MOST_REFUSED of the requests, and no more."""

NIGHT, FIRST, LAST = "2027-01-15", "2027-01-01", "2027-01-31"
MONTH = {"from_date": FIRST, "to_date": LAST}


def tool(name, action, **words):
    return f"{name} {action}", "tools/call", {"name": name, "arguments": {"action": action, **words}}


WRITES = [
    tool("cash", "add", direction="in", amount=500, date="2026-11-20", kind="opening", counterparty="Float", note="made up"),
    tool("feedback", "request", title="made up", body="made up"),
]
CASES = [
    ("tools/list", "tools/list", {}),
    tool("calendar", "upcoming"), tool("calendar", "find", **MONTH),
    tool("people", "list"), tool("sync", "status"),
    tool("money", "get", date=NIGHT), tool("money", "list", **MONTH), tool("money", "list_costs", **MONTH),
    tool("pos", "list_products"), tool("reservations", "list", date=NIGHT), tool("shifts", "list", **MONTH),
    tool("cash", "list", **MONTH), tool("cash", "summary", **MONTH), tool("cash", "balance"),
    tool("notifications", "list"), tool("bank", "card_income", date=NIGHT), tool("bank", "list_requests"),
    tool("invoices", "list"), tool("monthend", "status", month="2026-11"), tool("monthend", "pnl", month="2026-11"),
    tool("sales", "status"), tool("sales", "receipts", date=NIGHT), tool("sales", "products", date=NIGHT), tool("sales", "products", **MONTH),
    tool("sales", "categories", **MONTH), tool("sales", "nights", **MONTH), tool("sales", "attendance", date=NIGHT),
    tool("knowhow", "list"), tool("knowhow", "search", text="bar"), tool("recipes", "list"), tool("recipes", "drain", date=NIGHT),
    tool("supply", "order", **MONTH), tool("supply", "articles"), tool("cases", "list"), tool("feedback", "list"),
    tool("posting", "waiting_all"), tool("posting", "alerts"), tool("posting", "setup_show"), tool("inbox", "waiting"), tool("labour", "report", month="2026-11"),
]
MOST_REFUSED = 12
