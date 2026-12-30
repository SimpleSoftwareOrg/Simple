def safe_add(balance, amount, max_total):
    if amount > max_total - balance:
        raise OverflowError("sum exceeds limit")
    return balance + amount
