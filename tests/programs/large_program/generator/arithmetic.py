"""How the numbers and texts of Shade behave. The code that calculates the expected values uses these names."""

import copy
import math
import struct

INTS = {
    'u8': (0, 8),
    'u16': (0, 16),
    'u32': (0, 32),
    'u64': (0, 64),
    'i8': (1, 8),
    'i16': (1, 16),
    'i32': (1, 32),
    'i64': (1, 64)
}

SCALARS = list(INTS) + ['f64', 'f32', 'bool', 'char', 'string']


def rng_of(t):
    (s, b) = INTS[t]
    return (-(1 << b - 1), (1 << b - 1) - 1) if s else (0, (1 << b) - 1)


def fits(s, t):
    (a, b) = (rng_of(s), rng_of(t))
    return a[0] >= b[0] and a[1] <= b[1]


# arithmetic that follows the language: wrapping, rounding, texts


class Rejected(Exception):
    """This code cannot be used, so other code is written."""


def W(t, v):
    """An integer that wraps, as in the type."""
    (s, b) = INTS[t]
    v &= (1 << b) - 1
    return v - (1 << b) if s and v >> b - 1 else v


def F3(v):
    """Rounds to an `f32`."""
    try:
        return struct.unpack('f', struct.pack('f', v))[0]
    except OverflowError:
        return math.inf if v > 0 else -math.inf


def DIV(a, b):
    """A division of integers, rounded towards zero."""
    q = abs(a) // abs(b)
    return q if (a < 0) == (b < 0) else -q


def MOD(a, b):
    """The remainder of `DIV`."""
    return a - b * DIV(a, b)


def FD(a, b):
    """A division of floating-point numbers."""
    if b == 0:
        raise Rejected()
    return a / b


def FM(a, b):
    """The remainder of floating-point numbers."""
    if b == 0 or not math.isfinite(a):
        raise Rejected()
    return math.fmod(a, b)


def SH(t, a, n):
    """Shifts to the left, with only the lowest bits of the number of positions."""
    return W(t, a << (n & INTS[t][1] - 1))


def SR(t, a, n):
    """Shifts to the right, in the same way."""
    return a >> (n & INTS[t][1] - 1)


def F2I(t, v):
    """Converts a floating-point number to an integer: rounded, and limited to what fits."""
    if v != v:
        return 0
    (lo, hi) = rng_of(t)
    if math.isinf(v):
        return hi if v > 0 else lo
    return max(lo, min(hi, round(v)))


def FT(v, single=False):
    """A floating-point number as text."""
    if not math.isfinite(v):
        raise Rejected()
    if single:
        for p in range(1, 10):
            s = '%.*e' % (p - 1, v)
            if F3(float(s)) == v:
                break
    else:
        s = repr(v)
        s = '%.*e' % (
            max(0, len(s.split('e')[0].replace('-', '').replace('.', '').strip('0')) - 1),
            v
        ) if v else '0e+00'
    if not single:
        for p in range(1, 18):
            s = '%.*e' % (p - 1, v)
            if float(s) == v:
                break
    (m, e) = s.split('e')
    neg = m.startswith('-')
    m = m.lstrip('-')
    d = m.replace('.', '').rstrip('0') or '0'
    e = int(e)
    sci = d[0] + ('.' + d[1:] if len(d) > 1 else '') + 'e' + ('-' if e < 0 else '+') + '%02d' % abs(e)
    if e < 0:
        fix = '0.' + '0' * (-e - 1) + d
    elif len(d) <= e + 1:
        fix = d + '0' * (e + 1 - len(d))
    else:
        fix = d[:e + 1] + '.' + d[e + 1:]
    # written in full from 0.0001 up to 1e16
    r = fix if v == 0 or -4 <= e < 16 else sci
    if '.' not in r and 'e' not in r:
        r += '.0'
    return ('-' if neg or (v == 0 and math.copysign(1, v) < 0) else '') + r


def B(v):
    """A `bool` as text."""
    return 'true' if v else 'false'


def CHK(s):
    """The same as `text::checksum`."""
    (a, b) = (1, 0)
    for c in s:
        a = (a + ord(c)) % 65521
        b = (b + a) % 65521
    return (b << 16 | a) & 4294967295


def UP(s):
    """The same as `text::upper` for each character."""
    return ''.join((chr(ord(c) - 32) if 'a' <= c <= 'z' else c for c in s))


def LO(s):
    """The same as `text::lower` for each character."""
    return ''.join((chr(ord(c) + 32) if 'A' <= c <= 'Z' else c for c in s))


def BASE(v, b):
    """The same as `text::in_base`."""
    d = '0123456789abcdefghijklmnopqrstuvwxyz'
    r = ''
    while v >= b:
        r = d[v % b] + r
        v //= b
    return d[v] + r


class Steps:
    n = 0


def TICK():
    """Counts the passes of loops, so a program that would run too long is rejected."""
    Steps.n += 1
    if Steps.n > 4000:
        raise Rejected()


def CUT(s):
    """Rejects a text that would become too long."""
    if len(s) > 400:
        raise Rejected()
    return s


class Trail:
    """The same as `tracing::trail`."""
    v = 0


def TRACE(k):
    """The same as `tracing::mark`."""
    Trail.v = Trail.v * 31 + k & 4294967295

GLOBALS = dict(
    W=W,
    F3=F3,
    DIV=DIV,
    MOD=MOD,
    FD=FD,
    FM=FM,
    SH=SH,
    SR=SR,
    F2I=F2I,
    FT=FT,
    B=B,
    CHK=CHK,
    UP=UP,
    LO=LO,
    BASE=BASE,
    TICK=TICK,
    TRACE=TRACE,
    CUT=CUT,
    copy=copy,
    math=math
)
