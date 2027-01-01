"""Random expressions of a given type, in Shade and in Python."""

from arithmetic import INTS, SCALARS, fits
from literals import chance, lit, pick, rand_value, rng, text_of


class Expression:
    """An expression in both languages. `level` is the precedence of its outer operator, `is_name` tells whether it is only a name or element, and `is_constant` whether the compiler can calculate it: an overflow would then be an error in the source."""

    def __init__(self, shade, python, type, level=13, is_name=False, is_constant=False):
        self.shade = shade
        self.python = python
        self.type = type
        self.level = level
        self.is_name = is_name
        self.is_constant = is_constant

    def at(self, level):
        """the text for a place that needs at least this precedence"""
        return self.shade if self.level >= level else '(' + self.shade + ')'


class Variable:
    """`forms` are all ways to write it in Shade, and `plain` is its name if it can be captured or passed as a `ref`"""

    def __init__(self, python, type, forms, can_change=True, plain=None, const=False):
        self.python = python
        self.type = type
        self.forms = forms
        self.can_change = can_change
        self.plain = plain
        self.const = const


class Array:

    def __init__(self, python, type, n, forms, can_change=True):
        self.python = python
        self.type = type
        self.n = n
        self.forms = forms
        self.can_change = can_change


class Function:
    """something that can be called: `shade` and `python` are the texts before the parentheses"""

    def __init__(self, shade, python, parameter_types, result_type, cost=1, receiver=None):
        self.shade = shade
        self.python = python
        self.parameter_types = parameter_types
        self.result_type = result_type
        self.cost = cost
        self.receiver = receiver


class Scope:
    """all that an expression can use at one place"""

    def __init__(self, variables=(), arrays=(), functions=(), enums=()):
        (self.variables, self.arrays, self.functions, self.enums) = (
            list(variables),
            list(arrays),
            list(functions),
            list(enums)
        )

    def child(self):
        return Scope(self.variables, self.arrays, self.functions, self.enums)


class ExpressionWriter:

    def __init__(self, scope):
        self.scope = scope

    def literal(self, t):
        v = rand_value(t)
        e = Expression(lit(t, v), repr(v), t, 13)
        if t in INTS or t in ('f64', 'f32'):
            if v < 0:
                e.level = 12
            e.python = '(%r)' % v if t != 'f32' else 'F3(%r)' % v
        e.is_constant = True
        return e

    def typed_literal(self, t):
        e = self.literal(t)
        return Expression(
            '%s(%s)' % (t, e.shade),
            e.python,
            t,
            is_constant=True
        ) if t not in ('string', 'bool', 'char') else e

    def var(self, t):
        c = [v for v in self.scope.variables if v.type == t]
        if not c:
            return None
        v = rng.choice(c[-6:]) if chance(0.6) else rng.choice(c)
        f = rng.choice(v.forms)
        return Expression(f, v.python, t, 13, True, v.const)

    def elem(self, t):
        c = [a for a in self.scope.arrays if a.type == t]
        if not c:
            return None
        a = rng.choice(c)
        (i, ip) = self.index(a)
        return Expression(rng.choice(a.forms) + '[' + i + ']', '%s[%s]' % (a.python, ip), t, 13, True)

    def index(self, a):
        if a.n and chance(0.5):
            i = rng.randrange(a.n)
            return (str(i), str(i))
        f = rng.choice(a.forms)
        e = self.gen('u64' if chance(0.5) else pick('u8', 'u16', 'u32'), 0)
        return ('%s %% lengthof(%s)' % (e.at(11), f), '%s%%len(%s)' % (e.python, a.python))

    def call(self, t, d):
        c = [f for f in self.scope.functions if f.result_type == t]
        if not c:
            return None
        f = rng.choice(c)
        return self.call_of(f, d)

    def call_of(self, f, d):
        (sh, py) = ([], [])
        for q in f.parameter_types:
            if isinstance(q, str):
                e = self.gen(q, min(d - 1, 1), lit_ok=True)
                sh.append(e.at(6) if e.type == 'bool' or '<' in e.shade else e.shade)
                py.append(e.python)
            else:
                r = q(self)
                if r is None:
                    return None
                sh.append(r[0])
                py.append(r[1])
        return Expression(f.shade + '(' + ', '.join(sh) + ')', f.python + '(' + ', '.join(py) + ')', f.result_type)

    def gen(self, t, d, lit_ok=False):
        for _ in range(12):
            e = self.try_gen(t, d, lit_ok)
            if e is not None and len(e.shade) < 170:
                return e
        return self.typed_literal(t)

    def leaf(self, t, lit_ok):
        k = rng.random()
        if k < 0.72:
            e = self.var(t)
            if e:
                return e
        if k < 0.85:
            e = self.elem(t)
            if e:
                return e
        return self.literal(t) if lit_ok else self.typed_literal(t)

    def try_gen(self, t, d, lit_ok):
        if d <= 0:
            return self.leaf(t, lit_ok)
        k = rng.random()
        if k < 0.13:
            return self.leaf(t, lit_ok)
        if k < 0.25:
            return self.call(t, d)
        if k < 0.33:
            c = self.gen('bool', d - 1)
            (a, b) = (self.gen(t, d - 1), self.gen(t, d - 1))
            return Expression(
                '%s ? %s : %s' % (c.at(3), a.at(2), b.at(2)),
                '(%s if %s else %s)' % (a.python, c.python, b.python),
                t,
                2,
                is_constant=a.is_constant and b.is_constant
            )
        if t in INTS:
            return self.integer(t, d)
        if t in ('f64', 'f32'):
            return self.floating(t, d)
        if t == 'bool':
            return self.boolean(d)
        if t == 'char':
            return self.character(d)
        return self.text(d)

    def small(self, t, d):
        """an operand next to one of type t that is converted to t, or a literal"""
        if chance(0.3):
            return self.literal(t)
        c = [x for x in INTS if fits(x, t)]
        return self.gen(rng.choice(c) if chance(0.4) else t, d)

    def integer(self, t, d):
        k = rng.random()
        signed = INTS[t][0]
        if k < 0.38:
            o = pick('+', '-', '*', '&', '|', '^')
            lv = {'+': 10, '-': 10, '*': 11, '&': 8, '|': 6, '^': 7}[o]
            (a, b) = (self.gen(t, d - 1), self.small(t, d - 1))
            if a.is_constant and b.is_constant:
                return None
            if chance(0.25) and o != '-':
                if b.shade[0] != '-':
                    (a, b) = (b, a)
            return Expression(
                '%s %s %s' % (a.at(lv), o, b.at(lv + 1)),
                'W(%r,%s%s%s)' % (t, a.python, o, b.python),
                t,
                lv
            )
        if k < 0.47:
            o = pick('/', '%')
            a = self.gen(t, d - 1)
            b = self.gen(t, d - 1)
            if a.is_constant:
                return None
            # an odd divisor is never zero
            return Expression(
                '%s %s (%s | 1)' % (a.at(11), o, b.at(6)),
                'W(%r,%s(%s,(%s|1)))' % (t, 'DIV' if o == '/' else 'MOD', a.python, b.python),
                t,
                11
            )
        if k < 0.55:
            o = pick('<<', '>>')
            a = self.gen(t, d - 1)
            n = self.gen(rng.choice(list(INTS)), 0) if chance(0.5) else None
            if n is None:
                v = rng.randint(0, INTS[t][1] - 1)
                n = Expression(str(v), str(v), 'i64')
            if a.is_constant:
                return None
            return Expression(
                '%s %s %s' % (a.at(9), o, n.at(10)),
                '%s(%r,%s,%s)' % ('SH' if o == '<<' else 'SR', t, a.python, n.python),
                t,
                9
            )
        if k < 0.62:
            if signed and chance(0.5):
                a = self.gen(t, d - 1)
                return None if a.is_constant else Expression(
                    '-' + (a.at(12) if a.shade[0] != '-' else '(%s)' % a.shade),
                    'W(%r,-%s)' % (t, a.python),
                    t,
                    12
                )
            a = self.gen(t, d - 1)
            return Expression('~' + a.at(12), 'W(%r,~%s)' % (t, a.python), t, 12, is_constant=a.is_constant)
        if k < 0.76:
            o = rng.choice([x for x in INTS if x != t])
            a = self.gen(o, d - 1)
            return Expression('%s(%s)' % (t, a.shade), 'W(%r,%s)' % (t, a.python), t, is_constant=a.is_constant)
        if k < 0.82:
            a = self.gen(pick('f64', 'f32'), d - 1)
            return Expression('%s(%s)' % (t, a.shade), 'F2I(%r,%s)' % (t, a.python), t)
        if k < 0.87:
            a = self.gen('bool', d - 1)
            b = self.gen(t, d - 1)
            if chance(0.5):
                return Expression('%s(%s)' % (t, a.shade), 'int(%s)' % a.python, t)
            return None if b.is_constant else Expression(
                '%s + %s' % (b.at(10), a.at(11)),
                'W(%r,%s+int(%s))' % (t, b.python, a.python),
                t,
                10
            )
        if k < 0.91:
            a = self.gen('string', d - 1)
            f = pick('lengthof', 'text::checksum')
            return Expression(
                '%s(%s(%s))' % (t, f, a.shade),
                'W(%r,%s(%s))' % (t, 'len' if f == 'lengthof' else 'CHK', a.python),
                t
            )
        if k < 0.93 and t != 'u64':
            a = self.gen('char', d - 1)
            return Expression('%s(%s)' % (t, a.shade), 'W(%r,ord(%s))' % (t, a.python), t, is_constant=a.is_constant)
        if k < 0.96:
            f = pick('largest', 'smallest')
            (a, b) = (self.gen(t, d - 1), self.gen(t, d - 1))
            w = '<%s>' % t if chance(0.4) else ''
            return Expression(
                'collections::%s%s(%s, %s)' % (f, w, a.at(6), b.at(6)),
                '%s(%s,%s)' % ('max' if f == 'largest' else 'min', a.python, b.python),
                t
            )
        if self.scope.enums:
            e = rng.choice(self.scope.enums)
            n = rng.choice(e.names)
            return Expression('%s(%s::%s)' % (t, e.path, n[0]), 'W(%r,%d)' % (t, n[1]), t, is_constant=True)
        a = self.gen(t, d - 1)
        b = self.small(t, d - 1)
        x = 'x%d' % rng.randint(10, 9999)
        return Expression(
            '(%s %s) -> %s { return %s ^ %s; }(%s)' % (t, x, t, x, b.at(8), a.shade),
            'W(%r,(%s)^(%s))' % (t, a.python, b.python),
            t
        ) if not calls(b) and (not calls(a)) else None

    def floating(self, t, d):
        k = rng.random()
        r = (lambda p: 'F3(%s)' % p) if t == 'f32' else lambda p: '(%s)' % p
        if k < 0.5:
            o = pick('+', '-', '*')
            lv = {'+': 10, '-': 10, '*': 11}[o]
            a = self.gen(t, d - 1)
            if chance(0.35):
                q = self.gen(pick('u8', 'i8', 'u16', 'i16', 'i32') if t == 'f64' else pick('u8', 'i8', 'i16'), d - 1)
            else:
                q = self.gen(t, d - 1) if t == 'f32' or chance(0.8) else self.gen('f32', d - 1)
            return Expression('%s %s %s' % (a.at(lv), o, q.at(lv + 1)), r('%s%s%s' % (a.python, o, q.python)), t, lv)
        if k < 0.6:
            a = self.gen(t, d - 1)
            v = pick(2.0, 4.0, 0.5, 8.0, 3.0)
            return Expression('%s / %s' % (a.at(11), v), r('%s/%r' % (a.python, v)), t, 11)
        if k < 0.66:
            a = self.gen(t, d - 1)
            v = pick(2.5, 3.0, 7.25)
            return Expression('%s %% %s' % (a.at(11), v), r('FM(%s,%r)' % (a.python, v)), t, 11)
        if k < 0.74:
            a = self.gen(t, d - 1)
            return Expression('-' + (a.at(12) if a.shade[0] != '-' else '(%s)' % a.shade), '(-%s)' % a.python, t, 12)
        if k < 0.9:
            a = self.gen(
                pick('u8', 'i8', 'i16', 'u16', 'i32'),
                d - 1
            ) if t == 'f64' else self.gen(pick('u8', 'i8', 'i16'), d - 1)
            return Expression('%s(%s)' % (t, a.shade), 'float(%s)' % a.python, t)
        o = 'f32' if t == 'f64' else 'f64'
        a = self.gen(o, d - 1)
        return Expression('%s(%s)' % (t, a.shade), r(a.python), t)

    def boolean(self, d):
        k = rng.random()
        if k < 0.5:
            t = rng.choice(list(INTS) + ['i32', 'i32', 'f64', 'char', 'string'])
            o = pick('==', '!=', '<', '>', '<=', '>=')
            a = self.gen(t, d - 1)
            b = self.gen(t, d - 1, lit_ok=t not in ('char',))
            if t in INTS and chance(0.25):
                w = rng.choice([x for x in INTS if fits(x, t)])
                b = self.gen(w, d - 1)
            (pa, pb) = (a.python, b.python)
            if t == 'string':
                (pa, pb) = (pa + '.encode()', pb + '.encode()')
            return Expression('%s %s %s' % (a.at(6), o, b.at(6)), '(%s%s%s)' % (pa, o, pb), 'bool', 5)
        if k < 0.72:
            (a, b) = (self.gen('bool', d - 1), self.gen('bool', d - 1))
            o = pick('&&', '||')
            lv = 4 if o == '&&' else 3
            return Expression(
                '%s %s %s' % (a.at(lv), o, b.at(lv + 1)),
                '(%s %s %s)' % (a.python, 'and' if o == '&&' else 'or', b.python),
                'bool',
                lv
            )
        if k < 0.82:
            a = self.gen('bool', d - 1)
            return Expression('!' + a.at(12), '(not %s)' % a.python, 'bool', 12)
        if k < 0.9:
            a = self.gen(rng.choice(list(INTS)), d - 1)
            a.shade = '%s(%s)' % (a.type, a.shade) if a.is_name else a.shade
            return Expression('bool(%s)' % a.shade, '(%s!=0)' % a.python, 'bool')
        if k < 0.95:
            a = self.gen('string', d - 1)
            b = self.literal('string')
            return Expression(
                'text::contains(%s, %s)' % (a.shade, b.shade),
                '(%s in %s)' % (b.python, a.python),
                'bool'
            )
        a = self.gen('char', d - 1)
        return Expression(
            'text::is_letter(%s)' % a.shade,
            "(%s in 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_')" % a.python,
            'bool'
        )

    def character(self, d):
        k = rng.random()
        if k < 0.35:
            a = self.gen('char', d - 1)
            f = pick('upper', 'lower')
            return Expression(
                'text::%s(%s)' % (f, a.shade),
                '%s(%s)' % ('UP' if f == 'upper' else 'LO', a.python),
                'char'
            )
        if k < 0.7:
            a = self.gen('u8', d - 1)
            return Expression("char('a' + %s %% 26)" % a.at(11), 'chr(97+%s%%26)' % a.python, 'char', is_constant=a.is_constant)
        a = self.literal('string')
        i = self.gen('u8', d - 1)
        if len(a.python) < 4:
            return None
        n = len(eval(a.python))
        return Expression('%s[%s %% %d]' % (a.shade, i.at(11), n), '%s[%s%%%d]' % (a.python, i.python, n), 'char')

    def text(self, d):
        k = rng.random()
        if k < 0.55:
            a = self.gen('string', d - 1)
            b = self.gen(rng.choice(SCALARS + ['i32', 'string']), d - 1)
            if chance(0.3) and b.type != 'string':
                (a, b) = (
                    Expression('%s + %s' % (b.at(10), a.at(11)), '(%s+%s)' % (text_of(b), a.python), 'string', 10),
                    self.gen('string', d - 1)
                )
            return Expression('%s + %s' % (a.at(10), b.at(11)), 'CUT(%s+%s)' % (text_of(a), text_of(b)), 'string', 10)
        if k < 0.63:
            b = self.gen(rng.choice(SCALARS), d - 1)
            return Expression('string(%s)' % b.shade, text_of(b), 'string')
        if k < 0.7:
            a = self.gen('string', d - 1)
            return Expression('text::reverse(%s)' % a.shade, '%s[::-1]' % a.python, 'string')
        if k < 0.77:
            a = self.gen('string', d - 1)
            f = pick('upper', 'lower')
            return Expression(
                'text::change(%s, text::%s)' % (a.shade, f),
                '%s(%s)' % ('UP' if f == 'upper' else 'LO', a.python),
                'string'
            )
        if k < 0.84:
            a = self.gen('u16', d - 1)
            b = pick(2, 8, 16, 36)
            return Expression('text::in_base(%s, %d)' % (a.shade, b), 'BASE(%s,%d)' % (a.python, b), 'string')
        if k < 0.91:
            a = self.gen('string', d - 1)
            n = rng.randint(2, 9)
            f = pick('left', 'right')
            c = pick('.', '_', '0')
            return Expression(
                "text::pad_%s(%s, %d, '%s')" % (f, a.shade, n, c),
                '%s.%s(%d,%r)' % (a.python, 'rjust' if f == 'left' else 'ljust', n, c),
                'string'
            )
        a = self.literal('string')
        n = len(eval(a.python))
        i = rng.randint(0, n)
        c = rng.randint(0, n - i)
        v = self.var('string')
        if v and chance(0.6):
            return Expression(
                'substring(%s, 0, lengthof(%s) / %d)' % (v.shade, v.shade, c + 1),
                '%s[0:len(%s)//%d]' % (v.python, v.python, c + 1),
                'string'
            )
        return Expression('substring(%s, %d, %d)' % (a.shade, i, c), '%s[%d:%d]' % (a.python, i, i + c), 'string')


def calls(e):
    return '{' in e.shade or ')(' in e.shade
