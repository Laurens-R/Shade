"""Modules of the program, with their enums, structs, functions and tests."""

import copy
import math
import re

from arithmetic import GLOBALS, INTS, Rejected, SCALARS, Steps, Trail
from expressions import Array, ExpressionWriter, Function, Scope, Variable
from literals import chance, lit, lit_int, pick, rand_value, rng
from statements import Names, StatementWriter, as_argument, bind_outer

FIELD_NAMES = 'width_of cargo rate_a rate_b label title code flag sign weight_of level_of amount_of stamp letter grade cost_of zone lane slot_of color_of'.split()


class Record:

    def __init__(self, path, py, full=None):
        self.full = full or path
        (
            self.path,
            self.python,
            self.fields,
            self.arrays,
            self.enums,
            self.inner,
            self.methods,
            self.solid
        ) = (path, py, [], [], [], [], [], False)

    def bind(self, sc, sh, py, mut=True, methods=True):
        """gives the scope everything that can be reached through `sh`"""
        for (n, t) in self.fields:
            sc.variables.append(Variable(py + '.' + n, t, [sh + '.' + n], mut))
        for (n, t, m) in self.arrays:
            sc.arrays.append(Array(py + '.' + n, t, m, [sh + '.' + n], mut))
        for (n, e) in self.enums:
            sc.variables.append(Variable(py + '.' + n, 'i32', ['i32(%s.%s)' % (sh, n)], False))
        for (n, r) in self.inner:
            r.bind(sc, sh + '.' + n, py + '.' + n, mut, methods)
        if methods and mut:
            for m in self.methods:
                sc.functions.append(Function(sh + '.' + m[0], py + '.' + m[0], m[1], m[2], receiver=sh))

    def value(self, x, named=False, deep=1, far=False):
        """the text of a new value in both languages"""
        fs = []
        ps = []
        for (n, t) in self.fields:
            e = x.gen(t, deep, True)
            fs.append((n, '=', e.shade, e))
            ps.append(e.python)
        for (n, t, m) in self.arrays:
            es = [x.gen(t, 0, True) for _ in range(m)]
            fs.append((n, '=', '{ %s }' % ', '.join((e.shade for e in es)), None))
            ps.append('[%s]' % ','.join((e.python for e in es)))
        for (n, e) in self.enums:
            v = rng.choice(e.names)
            fs.append((n, '=', '%s::%s' % (e.path, v[0]), None))
            ps.append(str(v[1]))
        for (n, r) in self.inner:
            (a, b) = r.value(x, True if r.solid else chance(0.3), 0, True)
            fs.append((n, '=', a, None))
            ps.append(b)
        if self.solid:
            t = '%s(%s)' % (
                self.full if far else self.path,
                ', '.join((as_argument(f[3]) if f[3] else '%s' % f[2] for f in fs))
            )
        else:
            if chance(0.4) and (not any(('(' in f[2] for f in fs))):
                rng.shuffle(fs)
            t = '%s{ %s }' % (
                (self.full if far else self.path) + ' ' if named else '',
                ', '.join(('%s %s %s' % f[:3] for f in fs))
            )
        return (t, '%s(%s)' % (self.python, ','.join(ps)))


class EnumType:

    def __init__(self, path, names, base):
        (self.path, self.names, self.base) = (path, names, base)


class Module:
    all_funs = []
    all_records = []

    def __init__(self, name, index):
        self.name = name
        self.index = index
        self.names = Names()
        self.lines = []
        self.env = dict(GLOBALS)
        self.enums = []
        self.records = []
        self.functions = []
        self.tests = []
        self.checks = 0
        for f in Module.all_funs:
            self.env[f.python] = f.object
        for r in Module.all_records:
            self.env[r.python] = r.object
        self.foreign = rng.sample(Module.all_funs, min(3, len(Module.all_funs)))
        self.foreign_records = rng.sample(Module.all_records, min(1, len(Module.all_records)))

    def add(self, *l):
        for x in l:
            for y in x.split('\n'):
                self.lines.append('    ' + y if y else '')

    def scope(self):
        return Scope([], [], self.foreign + self.functions, self.enums)

    def run(self, py):
        exec(bind_outer(py) if 'OUTER_' in py else py, self.env)

    def value(self, py):
        return eval(py, self.env)


def literal_value(v, t):
    if t in INTS:
        return lit_int(int(v), chance(0.3))
    if t in ('f64', 'f32'):
        if not math.isfinite(v):
            raise Rejected()
        r = repr(float(v))
        if r == '-0.0':
            r = '0.0'
        return r
    if t == 'bool':
        return 'true' if v else 'false'
    return lit(t, v)


class Test:
    """a function that is run while it is written, so every result is known"""

    def __init__(self, m, title):
        self.module = m
        self.name = m.names.new('test_' + title)
        self.shade = ['func %s() {' % self.name, '    tracing::restart();']
        Trail.v = 0
        self.count = 0
        Steps.n = 0

    def add_shade(self, *l):
        for x in l:
            self.shade.append('    ' + x if x else '')

    def add_python(self, p):
        self.module.run(p)

    def check(self, sh, py, t):
        v = self.module.value(py)
        self.known(sh, v, t)
        return v

    def known(self, sh, v, t):
        self.add_shade('report::same(%s, %s, #);' % (sh, literal_value(v, t)))
        self.count += 1

    def trail(self):
        self.known('tracing::restart()', Trail.v, 'u32')
        Trail.v = 0

    def done(self):
        self.trail()
        self.shade.append('}')
        self.module.add('', *self.shade)
        self.module.tests.append(self.name)


def attempt(f, *a, tries=30, **k):
    """random code can divide by nothing or run too long; then other code is written"""
    for _ in range(tries):
        try:
            Steps.n = 0
            r = f(*a, **k)
            if r is not False:
                return r
        except (Rejected, OverflowError, RecursionError, ZeroDivisionError):
            pass
    return None

FUNCTIONS_WITH_A_TRACE = set()


def is_pure(py):
    """whether nothing is traced, also not in what it calls"""
    names = set(re.findall('F\\d+_\\w+', py))
    me = re.match('def (\\w+)', py).group(1)
    bad = 'TRACE' in py or any((n in FUNCTIONS_WITH_A_TRACE for n in names - {me})) or re.search(
        '\\.(update|measure|describe|adjust|score_of|advance|inspect|renew)\\w*\\(',
        py
    )
    if bad:
        FUNCTIONS_WITH_A_TRACE.add(me)
    return not bad


def snapshot(m):
    return (len(m.lines), len(m.tests), list(m.functions), set(m.names.used), list(m.records), list(m.enums))


def restore(m, q):
    del m.lines[q[0]:]
    del m.tests[q[1]:]
    m.functions = q[2]
    m.names.used = q[3]
    m.records = q[4]
    m.enums = q[5]


def family(f):

    def g(m, *a, **k):

        def once():
            q = snapshot(m)
            try:
                return f(m, *a, **k)
            except BaseException:
                restore(m, q)
                raise
        return attempt(once)
    g.__name__ = f.__name__
    return g


# enums and structs

ENUM_WORDS = 'idle ready busy closed north east south west small medium large huge solid liquid gas first second third draft sent paid lost'.split()


@family
def make_enum(m):
    n = m.names.new(pick('mode', 'kind', 'phase_of', 'size_class', 'status'))
    c = rng.randint(3, 6)
    w = rng.sample(ENUM_WORDS, c)
    base = pick(None, None, 'u8', 'i16', 'i64', 'u32')
    v = -1
    ns = []
    tx = []
    for x in w:
        if chance(0.4):
            a = rng.randint(0, 30)
            k = rng.random()
            if k < 0.6:
                v = a
                tx.append('%s = %s' % (x, lit_int(a)))
            elif k < 0.8:
                v = a + 4
                tx.append('%s = %d + %s(sizeof(i32))' % (x, a, base or 'i32') if base != 'i64' else '%s = %d' % (x, v))
            else:
                v = 1 << a % 6
                tx.append('%s = 1 << %d' % (x, a % 6))
        else:
            v += 1
            tx.append(x)
        ns.append((x, v))
    if chance(0.5):
        m.add('', '%s%s { %s }' % ('enum ' + (base + ' ' if base else ''), n, ', '.join(tx)))
    else:
        m.add(
            '',
            'enum %s%s {' % (base + ' ' if base else '', n),
            *['    %s%s' % (x, ',' if i < len(tx) - 1 else '') for (i, x) in enumerate(tx)],
            '}'
        )
    e = EnumType(m.name + '::' + n, ns, base or 'i32')
    e.local = n
    m.enums.append(e)
    return e


@family
def make_record(m, solid=False):
    n = m.names.new(
        pick(
            'crate',
            'parcel',
            'sample',
            'ticket',
            'order_line',
            'reading',
            'member',
            'machine_part',
            'plot',
            'vessel',
            'voucher',
            'track'
        )
    )
    r = Record(n, 'R%d_%s' % (m.index, n), m.name + '::' + n)
    r.solid = solid
    fn = rng.sample(FIELD_NAMES, rng.randint(3, 6))
    for f in fn:
        r.fields.append(
            (
                f,
                rng.choice(
                    ['i32', 'i32', 'i64', 'u8', 'u32', 'f64', 'string', 'string', 'bool', 'char', 'i16', 'f32', 'u64']
                )
            )
        )
    if chance(0.5):
        r.arrays.append(
            (
                pick('marks', 'history', 'dimensions'),
                rng.choice(['i32', 'i64', 'u8', 'f64', 'string']),
                rng.randint(2, 4)
            )
        )
    if m.enums and chance(0.6):
        r.enums.append((pick('current_kind', 'state_of'), rng.choice(m.enums)))
    plain = [x for x in m.records if not x.solid]
    if plain and chance(0.6):
        r.inner.append((pick('origin', 'base_part'), rng.choice(plain)))
    allf = [f[0] for f in r.fields] + [a[0] for a in r.arrays] + [e[0] for e in r.enums] + [i[0] for i in r.inner]
    L = ['struct %s {' % n]
    ty = [(a, t) for (a, t) in r.fields] + [
        (a, '%s[%d]' % (t, c)) for (a, t, c) in r.arrays
    ] + [(a, e.local) for (a, e) in r.enums] + [(a, i.path) for (a, i) in r.inner]
    for (a, t) in ty:
        d = ''
        if t in SCALARS and chance(0.4):
            d = ' = ' + lit(t, rand_value(t))
        L.append('    %s %s%s;' % (t, a, d))
    if solid:
        s2 = chance(0.5)
        L += [
            '',
            '    constructor(%s) {' % ', '.join(
                (
                    '%s %s' % (
                        ('const ref ' if t in SCALARS and t not in INTS and chance(0.4) else '') + t,
                        a if s2 else 'given_' + a
                    ) for (a, t) in ty
                )
            )
        ]
        L += ['        %s = %s;' % (('this.' + a, a) if s2 else (a, 'given_' + a)) for (a, t) in ty] + ['    }']
        mark = rng.randint(1, 90)
        L += ['', '    destructor() { tracing::mark(%s); }' % mark]
    P = ['class %s:' % r.python, ' def __init__(self,%s):' % ','.join(allf)] + ['  self.%s=%s' % (a, a) for a in allf]
    if solid:
        P += [' def release(self):', '  TRACE(%d)' % mark] + [
            '  self.%s.release()' % a for (a, i) in r.inner if i.solid
        ]
    P += [
        ' def clone(self): return %s(%s)' % (
            r.python,
            ','.join(
                (
                    'list(self.%s)' % a if a in [x[0] for x in r.arrays] else 'self.%s.clone()' % a if a in [x[0] for x in r.inner] else 'self.' + a for a in allf
                )
            )
        )
    ]
    for _ in range(rng.randint(2, 4)):
        sc = Scope(
            [],
            [],
            [f for f in m.functions + m.foreign if all((isinstance(p, str) for p in f.parameter_types))],
            m.enums
        )
        for (a, t) in r.fields:
            sc.variables.append(Variable('self.' + a, t, [a, 'this.' + a]))
        for (a, t, c) in r.arrays:
            sc.arrays.append(Array('self.' + a, t, c, [a, 'this.' + a]))
        for (a, e) in r.enums:
            sc.variables.append(Variable('self.' + a, 'i32', ['i32(%s)' % a], False))
        for (a, i) in r.inner:
            i.bind(sc, a, 'self.' + a)
        for x in r.methods:
            sc.functions.append(Function(x[0], 'self.' + x[0], x[1], x[2], receiver='this'))
        nm = Names()
        nm.used |= set(allf) | m.names.used | {x[0] for x in r.methods} | {'marks', 'history'}
        name = nm.new(pick('update', 'measure', 'describe', 'adjust', 'score_of', 'advance', 'inspect', 'renew'))
        m.names.used.add(name)
        pt = [rng.choice(['i32', 'string', 'u8', 'f64', 'bool', 'i64']) for _ in range(rng.randint(0, 2))]
        pn = [nm.new(pick('by', 'with', 'extra', 'other_value')) for _ in pt]
        ret = rng.choice(SCALARS + ['i32', 'string'])
        for (p, t) in zip(pn, pt):
            sc.variables.append(Variable('v_' + p, t, [p], True, p))
        b = StatementWriter(sc, ret, nm)
        b.py_params = ['v_' + p for p in pn]
        b.python_level = 2
        b.shade_level = 2
        for _ in range(rng.randint(1, 5)):
            b.statement()
        e = b.e(ret, 2, True)
        L += [
            '',
            '    func %s(%s) -> %s {' % (name, ', '.join(('%s %s' % x for x in zip(pt, pn))), ret)
        ] + b.shade + ['        return %s;' % e.shade, '    }']
        P += [
            ' def %s(self%s):' % (name, ''.join((',v_' + p for p in pn)))
        ] + b.python + ['  ' + '      return %s' % e.python]
        r.methods.append((name, pt, ret))
    m.add('', *L, '}')
    m.run('\n'.join(P))
    r.object = m.env[r.python]
    m.records.append(r)

    # tried immediately, so the methods are known to end
    t = Test(m, 'of_' + n)
    x = ExpressionWriter(Scope())
    vs = []
    for i in range(2):
        (a, b) = r.value(x, False)
        v = t_name = ['one', 'two'][i]
        k = rng.random()
        if solid:
            t.add_shade('%s %s = %s;' % (n, v, a) if k < 0.5 else 'owned ref %s %s := new %s;' % (n, v, a))
        else:
            t.add_shade('%s %s = %s;' % (n, v, a) if k < 0.6 else 'owned ref %s %s := new %s;' % (n, v, a))
        t.add_python('%s=%s' % (v, b))
        vs.append(v)
    sc = Scope([], [], [], m.enums)
    for v in vs:
        r.bind(sc, v, v)
    if not solid:
        t.add_shade('%s three = %s;' % (n, vs[0]))
        t.add_python('three=one.clone()')
        r.bind(sc, 'three', 'three')
        vs.append('three')
    calls_writer = ExpressionWriter(sc)
    for _ in range(rng.randint(3, 6)):
        c = [f for f in sc.functions]
        f = rng.choice(c)
        e = calls_writer.call_of(f, 1)
        t.check(e.shade, e.python, f.result_type)
    for v in vs:
        for (a, ty_) in rng.sample(r.fields, min(2, len(r.fields))):
            t.check('%s.%s' % (v, a), '%s.%s' % (v, a), ty_)
        for (a, ty_, c) in r.arrays:
            i = rng.randrange(c)
            t.check('%s.%s[%d]' % (v, a, i), '%s.%s[%d]' % (v, a, i), ty_)
    if solid:
        t.trail()
        t.add_shade('{ %s temporary = %s; }' % (n, r_value(r, t)))
        t.add_python('temporary.release()')
    t.done()
    if not solid:
        r2 = copy.copy(r)
        r2.path = m.name + '::' + n
        Module.pending.append(r2)
    return r


def r_value(r, t):
    (a, b) = r.value(ExpressionWriter(Scope()))
    t.add_python('temporary=%s' % b)
    return a

Module.pending = []


# functions with all kinds of statements


@family
def make_function(m):
    nm = Names()
    nm.used |= {f.shade for f in m.functions} | m.names.used | set(FIELD_NAMES) | {e.path for e in m.enums}
    name = m.names.new(
        pick(
            'estimate',
            'settle',
            'resolve',
            'combine',
            'plan_for',
            'derive',
            'blend',
            'rank',
            'audit',
            'compare_all',
            'simulate',
            'forecast'
        )
    )
    nm.used.add(name)
    sc = m.scope()
    ps = []
    pp = []
    kinds = []
    for _ in range(rng.randint(1, 3)):
        t = rng.choice(['i32', 'i32', 'i64', 'u8', 'string', 'f64', 'bool', 'u32', 'char'])
        n = nm.new(pick('amount', 'limit_of', 'text_of', 'ratio_of', 'start', 'goal'))
        how = pick('', '', '', 'const ', 'const ref ')
        ps.append('%s%s %s' % (how, t, n))
        pp.append('v_' + n)
        sc.variables.append(Variable('v_' + n, t, [n], how == '', n if how == '' else None))
        kinds.append(('s', t))
    plain = [r for r in m.records if not r.solid] + m.foreign_records
    if plain and chance(0.75):
        r = rng.choice(plain)
        n = nm.new(pick('subject', 'item', 'target'))
        how = pick('ref', 'ref', 'value', 'const ref')
        ps.append('%s%s %s' % (how + ' ' if how != 'value' else '', r.path, n))
        pp.append('v_' + n)
        r.bind(sc, n, 'v_' + n, how != 'const ref')
        kinds.append(('r', r, how))
    if chance(0.5):
        t = rng.choice(['i32', 'i64', 'string', 'f64', 'u8'])
        n = nm.new(pick('series', 'inputs', 'numbers'))
        how = pick('', '', 'const ref ')
        how = 'const ' if how else ''
        c = rng.randint(2, 4)
        ps.append('%s%s[] %s' % (how, t, n))
        pp.append('v_' + n)
        sc.arrays.append(Array('v_' + n, t, c, [n], not how))
        kinds.append(('a', t, c))
    ret = rng.choice(['i32', 'i32', 'i64', 'string', 'string', 'f64', 'u32', 'bool', 'u64', 'u8', 'char', 'i16'])
    b = StatementWriter(sc, ret, nm)
    b.py_params = pp
    for _ in range(rng.randint(5, 11)):
        b.statement()
    e = b.e(ret, 2, True)
    py = 'def F%d_%s(%s):\n%s\n    return %s' % (m.index, name, ','.join(pp), '\n'.join(b.python), e.python)
    fn = 'F%d_%s' % (m.index, name)
    m.run(py)
    m.add('', 'func %s(%s) -> %s {' % (name, ', '.join(ps), ret), *b.shade, '    return %s;' % e.shade, '}')
    t = Test(m, name)
    x = ExpressionWriter(Scope())
    cost = 0
    for i in range(rng.randint(2, 3)):
        a = []
        q = []
        after = []
        for k in kinds:
            if k[0] == 's':
                y = x.literal(k[1])
                a.append(y.shade)
                q.append(y.python)
            elif k[0] == 'r':
                (sv, pv) = k[1].value(x, False)
                v = 'subject_%d' % i
                t.add_shade('%s %s = %s;' % (k[1].path, v, sv))
                t.add_python('%s=%s' % (v, pv))
                a.append(v)
                q.append(v + ('.clone()' if k[2] == 'value' else ''))
                after.append((k[1], v))
            else:
                ys = [x.literal(k[1]) for _ in range(k[2])]
                l = '{ %s }' % ', '.join((y.shade for y in ys))
                if chance(0.4):
                    a.append(l)
                    q.append('[%s]' % ','.join((y.python for y in ys)))
                else:
                    v = 'numbers_%d' % i
                    t.add_shade(
                        '%s[%d] %s = %s;' % (k[1], k[2], v, l) if chance(0.5) else 'owned %s[] %s := %s;' % (k[1], v, l)
                    )
                    t.add_python('%s=[%s]' % (v, ','.join((y.python for y in ys))))
                    a.append(v)
                    q.append(v)
        s0 = Steps.n
        t.check('%s(%s)' % (name, ', '.join(a)), '%s(%s)' % (fn, ','.join(q)), ret)
        cost = max(cost, Steps.n - s0)
        for (r, v) in after:
            (f, ty_) = rng.choice(r.fields)
            t.check('%s.%s' % (v, f), '%s.%s' % (v, f), ty_)
    t.done()
    if all((k[0] == 's' for k in kinds)) and cost < 60:
        f = Function(name, fn, [k[1] for k in kinds], ret)
        m.functions.append(f)
        f.object = m.env[fn]
        f.pure = is_pure(py)
        if chance(0.5):
            g = Function(m.name + '::' + name, fn, f.parameter_types, ret)
            g.object = f.object
            g.pure = f.pure
            Module.pending.append(g)
    return True
