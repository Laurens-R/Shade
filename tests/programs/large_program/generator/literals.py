"""Random values, and how they are written in Shade."""

import random

from arithmetic import INTS, rng_of

rng = random.Random(20261225)


def pick(*a):
    return rng.choice(a)


def chance(p):
    return rng.random() < p


def esc(c):
    return {'\n': '\\n', '\t': '\\t', '"': '\\"', '\\': '\\\\', '\x00': '\\0', '\r': '\\r'}.get(c, c)


def lit_string(s):
    return '"' + ''.join((esc(c) for c in s)) + '"'


def lit_char(c):
    return "'" + ("\\'" if c == "'" else '"' if c == '"' else esc(c)) + "'"


def group(d):
    if len(d) > 4 and chance(0.4):
        o = ''
        for (i, c) in enumerate(reversed(d)):
            if i and i % 3 == 0:
                o = '_' + o
            o = c + o
        return o
    return d


def lit_int(v, fancy=True):
    a = abs(v)
    if fancy and chance(0.12):
        s = ('0x%X' if chance(0.5) else '0x%x') % a
    elif fancy and a < 256 and chance(0.06):
        s = '0b' + bin(a)[2:]
    else:
        s = group(str(a))
    return '-' + s if v < 0 else s


def lit_float(v):
    s = repr(float(v))
    if 'e' in s:
        return s
    return s


def lit(t, v):
    if t in INTS:
        return lit_int(v)
    if t in ('f64', 'f32'):
        return lit_float(v)
    if t == 'bool':
        return pick('true', 'true', 'True', 'TRUE') if v else pick('false', 'false', 'False', 'FALSE')
    if t == 'char':
        return lit_char(v)
    return lit_string(v)

WORDS = 'amber basil cedar delta ember fjord grape hazel ivory jade kelp lemon maple nectar olive pearl quartz raven slate thyme umber velvet willow xenon yarrow zinc été straße €uro naïve'.split()


def rand_value(t):
    if t in INTS:
        (lo, hi) = rng_of(t)
        k = rng.random()
        if k < 0.6:
            v = rng.randint(0, 20) if lo == 0 or chance(0.6) else -rng.randint(1, 20)
        elif k < 0.85:
            v = rng.randint(max(lo, -3000), min(hi, 3000))
        else:
            v = pick(lo + 1 if lo else 0, hi, hi - 1, hi // 2, rng.randint(lo + 1, hi))
        return max(lo, min(hi, v))
    if t in ('f64', 'f32'):
        return rng.randint(-400, 400) / pick(1.0, 2.0, 4.0, 8.0)
    if t == 'bool':
        return chance(0.5)
    if t == 'char':
        return pick(*'abcxyzABC019 _-+é€')
    return pick('', *WORDS) if chance(0.8) else pick(*WORDS) + pick(' ', '-', '/', '\\', '"', '\t') + pick(*WORDS)


# the text of a value for `string +`


def text_of(e):
    if e.type in INTS:
        return 'str(%s)' % e.python
    if e.type == 'f64':
        return 'FT(%s)' % e.python
    if e.type == 'f32':
        return 'FT(%s,True)' % e.python
    if e.type == 'bool':
        return 'B(%s)' % e.python
    return e.python
