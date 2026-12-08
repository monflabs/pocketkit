"""PC-G850 8-byte BCD number format (see research/850VS_DISCOVERY.md section 5.1).

byte0 = exp hundreds|tens, byte1 = exp units|sign nibble (0 +, 8 -, 4 DMS),
bytes 2..7 = 12 mantissa digits d0.d1d2..., exponent -99..99 stored as 1000+e if negative.
"""
from decimal import Decimal, getcontext

getcontext().prec = 40


def encode(value, digits=12):
    d = Decimal(value)
    if d == 0:
        return bytes(8)
    sign = 8 if d < 0 else 0
    d = abs(d)
    exp = d.adjusted()
    mant = (d.scaleb(-exp)).quantize(Decimal(1).scaleb(-(digits - 1)))
    if mant >= 10:                    # rounding carried
        exp += 1
        mant = (d.scaleb(-exp)).quantize(Decimal(1).scaleb(-(digits - 1)))
    ds = str(mant).replace(".", "").ljust(12, "0")[:12]
    e = exp if exp >= 0 else 1000 + exp
    es = f"{e:03d}"
    b = [int(es[0]) << 4 | int(es[1]), int(es[2]) << 4 | sign]
    b += [int(ds[i]) << 4 | int(ds[i + 1]) for i in range(0, 12, 2)]
    return bytes(b)


def decode(b):
    b = bytes(b)
    e = (b[0] >> 4) * 100 + (b[0] & 15) * 10 + (b[1] >> 4)
    if e >= 500:
        e -= 1000
    ds = "".join(f"{x >> 4}{x & 15}" for x in b[2:8])
    if any(int(c) > 9 for c in ds):
        raise ValueError(f"not BCD: {b.hex()}")
    m = Decimal(ds[0] + "." + ds[1:])
    v = m.scaleb(e)
    return -v if (b[1] & 0x08) else v


def flags(b):
    return b[1] & 0x0F
