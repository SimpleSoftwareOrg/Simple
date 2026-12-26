def safe_mul(unit, count, max_total):
    if count != 0 and unit > max_total // count:
        raise OverflowError("product exceeds limit")
    return unit * count
