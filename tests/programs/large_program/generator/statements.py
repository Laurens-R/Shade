"""Random statements: declarations, branches, loops, lambdas and references."""

import ast

from arithmetic import INTS, SCALARS
from expressions import Array, Expression, ExpressionWriter, Function, Scope, Variable, calls
from literals import chance, pick, rng, text_of


class Names:

    def __init__(self):
        self.used = set()
        self.n = 0
    WORD = 'total weight height margin offset level depth stock price rate share limit index score delta width bonus credit debit speed angle count_of quota range_of mark seed phase tone tally ratio balance'.split()

    def new(self, base=None):
        b = base or rng.choice(self.WORD)
        n = b
        k = 1
        while n in self.used:
            k += 1
            n = '%s_%d' % (b, k)
        self.used.add(n)
        return n


class StatementWriter:
    """writes the same statements in Shade and in Python"""

    def __init__(self, scope, ret, names, self_mut=True):
        self.scope = scope
        self.result_type = ret
        self.names = names
        self.shade = []
        self.python = []
        self.shade_level = 1
        self.python_level = 1
        self.loop = 0
        self.extra = []
        self.pointers = set()
        self.locals = []
        self.depth = 0
        self.guards = 0

    def add_shade(self, t):
        self.shade.append('    ' * self.shade_level + t)

    def add_python(self, t):
        self.python.append('    ' * self.python_level + t)

    def e(self, t, d=2, lit_ok=False):
        return ExpressionWriter(self.scope).gen(t, d, lit_ok)

    def scalar(self):
        return rng.choice(
            ['i32'] * 4 + [
                'i64',
                'u64',
                'u8',
                'i16',
                'u32',
                'f64',
                'string',
                'string',
                'bool',
                'char',
                'f32',
                'i8',
                'u16'
            ]
        )

    # declarations

    def declare(self, t=None):
        t = t or self.scalar()
        n = self.names.new()
        py = 'v_' + n
        e = self.e(t, 2, True)
        k = rng.random()
        mut = True
        const = False
        plain = n
        if k < 0.4:
            self.add_shade('%s %s = %s;' % (t, n, e.shade))
            forms = [n]
        elif k < 0.47:
            if e.is_name or e.level == 2:
                self.add_shade('%s %s = %s;' % (t, n, e.shade))
            else:
                self.add_shade('%s %s <- %s;' % (t, n, e.shade))
            forms = [n]
        elif k < 0.55:
            e = self.e(t, 2)
            self.add_shade('var %s = %s;' % (n, e.shade))
            forms = [n]
        elif k < 0.62:
            self.add_shade('const %s %s = %s;' % (t, n, e.shade))
            forms = [n]
            mut = False
            const = e.is_constant
            plain = None
        elif k < 0.69:
            u = self.scalar()
            f = self.e(u, 1, True)
            self.add_shade(
                'collections::pair<%s, %s> %s = { %s };' % (
                    t,
                    u,
                    n,
                    ', '.join(
                        rng.sample(['first = ' + e.shade, 'second = ' + f.shade], 2)
                    ) if not (
                        calls(e) or calls(f) or '(' in e.shade + f.shade
                    ) else 'first = %s, second = %s' % (e.shade, f.shade)
                )
            )
            forms = [n + '.first']
            plain = None
            self.add_python('%s=%s' % (py, e.python))
            self.add_python('%s_second=%s' % (py, f.python))
            self.add(Variable(py + '_second', u, [n + '.second']), n)
            self.add(Variable(py, t, forms), n)
            return
        elif k < 0.76:
            m = rng.randint(1, 3)
            j = rng.randrange(m)
            xs = [self.e(t, 1, True) for _ in range(m)]
            self.add_shade('%s[%d] %s = { %s };' % (t, m, n, ', '.join((as_argument(x) for x in xs))))
            self.add_python('%s=[%s]' % (py, ','.join((x.python for x in xs))))
            self.scope.arrays.append(Array(py, t, m, [n]))
            self.scope.variables.append(Variable('%s[%d]' % (py, j), t, ['%s[%d]' % (n, j)]))
            return
        elif k < 0.83:
            self.add_shade(
                'owned ref collections::pair<%s, i32> %s := new { first = %s, second = %d };' % (
                    t,
                    n,
                    e.shade,
                    rng.randint(0, 9)
                )
            )
            forms = [n + '.first']
            plain = None
        elif k < 0.88:
            self.add_shade('collections::option<%s> %s = collections::option<%s>(%s);' % (t, n, t, e.shade))
            forms = [n + '.get()']
            plain = None
        elif k < 0.94:
            e2 = self.e(t, 2, True)
            self.add_shade('%s %s;' % (t, n))
            self.add_shade('%s = %s;' % (n, e2.shade))
            e = e2
            forms = [n]
        else:
            self.add_shade('const ref %s %s := %s;' % (t, n, typed(e)))
            forms = [n]
            mut = False
            plain = None
            if e.is_name and (not e.is_constant):
                return self.undo_ref(n, e, t)
        self.add_python('%s=%s' % (py, e.python))
        self.add(Variable(py, t, forms, mut, plain, const), n)

    def undo_ref(self, n, e, t):
        """@c a reference to a variable follows that variable, so it is only another way to read it"""
        self.scope.variables.append(
            Variable(e.python, t, [n], False)
        ) if '%' not in e.python and '[' not in e.python else None

    def add(self, v, n):
        self.scope.variables.append(v)

    def alias(self):
        c = [
            v for v in self.scope.variables if v.can_change and v.type != 'string' or (
                v.can_change and v.type == 'string'
            )
        ]
        if not c:
            return self.declare()
        v = rng.choice(c)
        n = self.names.new(pick('same', 'other', 'place', 'here'))
        f = rng.choice(v.forms)
        k = pick('ref', 'ref', 'ptr', 'const ref', 'const ptr', 'var')
        if v.type in ('string', 'bool', 'u8') and 'ptr' in k:
            k = 'ref'
        if k == 'var' and f in self.pointers:
            k = 'ref'
        if 'ptr' in k:
            self.pointers.add(n)
        if k == 'var':
            self.add_shade('var %s := %s;' % (n, f))
            k = 'ref'
        else:
            self.add_shade('%s %s %s := %s;' % (k, v.type, n, f))
        self.scope.variables.append(
            Variable(v.python, v.type, [n] + ([f] if chance(0.5) else []), not k.startswith('const'))
        )

    def new_array(self):
        t = self.scalar()
        n = self.names.new(pick('items', 'values', 'row', 'samples', 'parts'))
        m = rng.randint(2, 5)
        xs = [self.e(t, 1, True) for _ in range(m)]
        py = 'v_' + n
        l = '{ %s }' % ', '.join((as_argument(x) for x in xs))
        k = rng.random()
        if k < 0.35:
            self.add_shade('%s[%d] %s = %s;' % (t, m, n, l))
            f = [n]
        elif k < 0.7:
            self.add_shade('owned %s[] %s := %s;' % (t, n, l))
            f = [n]
        elif k < 0.85:
            self.add_shade('owned %s[] %s := %s[%d];' % (t, n, t, m))
            self.add_shade('%s = %s;' % (n, l))
            f = [n]
        else:
            self.add_shade('owned %s[] %s := %s;' % (t, n, l))
            v = self.names.new('view')
            self.add_shade('%s[] %s := %s;' % (t, v, n))
            f = [n, v]
        self.add_python('%s=[%s]' % (py, ','.join((x.python for x in xs))))
        self.scope.arrays.append(Array(py, t, m, f))

    # changes

    def target(self):
        c = [v for v in self.scope.variables if v.can_change]
        a = [a for a in self.scope.arrays if a.can_change]
        if a and chance(0.25):
            a = rng.choice(a)
            i = rng.randrange(a.n)
            return ('%s[%d]' % (rng.choice(a.forms), i), '%s[%d]' % (a.python, i), a.type)
        if not c:
            return None
        v = rng.choice(c[-8:])
        return (rng.choice(v.forms), v.python, v.type)

    def assign(self):
        t = self.target()
        if not t:
            return self.declare()
        (f, p, t) = t
        k = rng.random()
        if t in INTS and k < 0.55:
            o = pick('+', '-', '*', '&', '|', '^', '<<', '>>', '/', '%')
            if o in ('<<', '>>'):
                e = self.e(pick('u8', 'i32', t), 1, True)
                x = '%s(%r,%s,%s)' % ('SH' if o == '<<' else 'SR', t, p, e.python)
            elif o in '/%':
                a = self.e(t, 1)
                e = Expression('%s | 1' % a.at(6), '(%s|1)' % a.python, t, 6)
                x = 'W(%r,%s(%s,%s))' % (t, 'DIV' if o == '/' else 'MOD', p, e.python)
            else:
                e = ExpressionWriter(self.scope).small(t, 1)
                x = 'W(%r,%s%s%s)' % (t, p, o, e.python)
            self.add_shade('%s %s= %s;' % (f, o, e.shade))
            self.add_python('%s=%s' % (p, x))
            return
        if t in INTS and k < 0.68:
            o = pick('++', '--')
            self.add_shade(f + o + ';' if chance(0.6) else o + f + ';')
            self.add_python('%s=W(%r,%s%s1)' % (p, t, p, o[0]))
            return
        if t in ('f64', 'f32') and k < 0.5:
            o = pick('+', '-', '*')
            e = self.e(t, 1, True)
            x = '%s%s%s' % (p, o, e.python)
            self.add_shade('%s %s= %s;' % (f, o, e.shade))
            self.add_python('%s=%s' % (p, x if t == 'f64' else 'F3(%s)' % x))
            return
        if t == 'string' and k < 0.6:
            e = self.e(rng.choice(SCALARS), 1)
            self.add_shade('%s += %s;' % (f, e.shade))
            self.add_python('%s=CUT(%s+%s)' % (p, p, text_of(e)))
            return
        same = [
            v for v in self.scope.variables if v.can_change and v.type == t and (v.python != p) and ('[' not in v.python + p) and v.plain
        ]
        if same and k > 0.86 and [v for v in self.scope.variables if v.python == p and v.plain == f]:
            v = rng.choice(same)
            self.add_shade('collections::swap(%s, %s);' % (f, v.plain))
            self.add_python('%s,%s=%s,%s' % (p, v.python, v.python, p))
            return
        e = self.e(t, 2, True)
        self.add_shade('%s = %s;' % (f, e.shade))
        self.add_python('%s=%s' % (p, e.python))

    # blocks

    def inside(self, count, py_head, extra=None, closed=True):
        """the body of something with braces; the caller has written its start"""
        old = self.scope
        self.scope = old.child()
        self.shade_level += 1
        self.python_level += 1
        self.depth += 1
        if py_head:
            self.add_python(py_head)
        if extra:
            extra()
        for _ in range(count):
            self.statement()
        self.add_python('pass')
        self.depth -= 1
        self.shade_level -= 1
        self.python_level -= 1
        self.scope = old

    def branch(self):
        c = self.e('bool' if chance(0.8) else rng.choice(list(INTS)), 2)
        c = Expression('%s(%s)' % (c.type, c.shade), c.python, c.type) if c.is_name else c
        self.add_shade('if (%s) {' % c.shade)
        self.add_python('if %s:' % c.python)
        self.inside(rng.randint(1, 3), None)
        while chance(0.25):
            c = self.e('bool', 2)
            self.add_shade('} else if (%s) {' % c.shade)
            self.add_python('elif %s:' % c.python)
            self.inside(rng.randint(1, 2), None)
        if chance(0.5):
            self.add_shade('} else {')
            self.add_python('else:')
            self.inside(rng.randint(1, 2), None)
        self.add_shade('}')

    def leave(self):
        k = rng.random()
        c = self.e('bool', 2)
        if self.loop and k < 0.7:
            w = pick('break', 'continue')
            self.add_shade('if (%s) { %s; }' % (c.shade, w))
            self.add_python('if %s: %s' % (c.python, w))
        elif self.result_type and self.loop_return_ok():
            e = self.e(self.result_type, 1, True)
            self.add_shade('if (%s) { return %s; }' % (c.shade, e.shade))
            self.add_python('if %s: return %s' % (c.python, e.python))
        else:
            self.assign()

    def loop_return_ok(self):
        return True

    def repeat(self):
        k = rng.random()
        self.loop += 1
        n = self.names.new(pick('i', 'j', 'k', 'step', 'round'))
        py = 'v_' + n
        c = rng.randint(2, 5)

        def visible(t, mut=False):
            return lambda : (self.add_python('TICK()'), self.scope.variables.append(Variable(py, t, [n], mut)))
        if k < 0.3:
            t = pick('i32', 'i32', 'u64', 'u8', 'i64')
            st = rng.randint(0, 3)
            if chance(0.7):
                self.add_shade(
                    'for (%s %s = %d; %s < %d; %s) {' % (t, n, st, n, st + c, pick('%s++', '++%s', '%s += 1') % n)
                )
                self.add_python('for %s in range(%d,%d):' % (py, st, st + c))
            else:
                self.add_shade(
                    'for (%s %s = %d; %s > %d; %s) {' % (t, n, st + c, n, st, pick('%s--', '--%s', '%s -= 1') % n)
                )
                self.add_python('for %s in range(%d,%d,-1):' % (py, st + c, st))
            self.inside(rng.randint(1, 3), None, visible(t))
            self.add_shade('}')
        elif k < 0.45:
            t = pick('i32', 'u8', 'i64')
            self.add_shade('%s %s = %d;' % (t, n, c))
            self.add_python('%s=%d' % (py, c))
            if chance(0.5):
                self.add_shade('while (%s--) {' % n)
                self.add_python('while True:')
                h = '%s=W(%r,%s-1)' % (py, t, py)
            else:
                self.add_shade('while (%s > 0) {' % n)
                self.add_python('while %s>0:' % py)
                h = None

            def start():
                if h:
                    self.add_python('if %s==0: %s; break' % (py, h))
                    self.add_python(h)
                else:
                    self.add_shade('%s -= 1;' % n)
                    self.add_python('%s-=1' % py)
                visible(t)()
            self.inside(rng.randint(1, 3), None, start)
            self.add_shade('}')
        elif k < 0.8 and self.scope.arrays:
            a = rng.choice(self.scope.arrays)
            f = rng.choice(a.forms)
            m = pick('copy', 'ref', 'var', 'const')
            if m in ('ref', 'var') and (not a.can_change):
                m = 'const'
            self.add_shade(
                'foreach (%s %s in %s) {' % (
                    {'copy': a.type, 'ref': 'ref ' + a.type, 'var': 'var', 'const': 'const ref ' + a.type}[m],
                    n,
                    f
                )
            )
            if m == 'copy':
                self.add_python('for %s in list(%s) if False else iter(%s):' % (py, a.python, a.python))
                self.inside(rng.randint(1, 3), None, visible(a.type, True))
            else:
                # the element itself, so a change through the array is visible as well
                self.add_python('for %s_at in range(len(%s)):' % (py, a.python))
                self.inside(
                    rng.randint(1, 3), None, lambda : (
                        self.add_python('TICK()'),
                        self.scope.variables.append(Variable('%s[%s_at]' % (a.python, py), a.type, [n], m != 'const'))
                    )
                )
            self.add_shade('}')
        elif k < 0.92:
            e = self.e('string', 1)
            self.add_shade('foreach (%s %s in %s) {' % (pick('char', 'var'), n, e.shade))
            self.add_python('for %s in %s:' % (py, e.python))
            self.inside(rng.randint(1, 2), None, visible('char', True))
            self.add_shade('}')
        else:
            t = self.scalar()
            xs = [self.e(t, 1, True) for _ in range(rng.randint(1, 4))]
            self.add_shade('foreach (%s %s in { %s }) {' % (t, n, ', '.join((as_argument(x) for x in xs))))
            self.add_python('for %s in [%s]:' % (py, ','.join((x.python for x in xs))))
            self.inside(rng.randint(1, 3), None, visible(t, True))
            self.add_shade('}')
        self.loop -= 1

    def guard(self):
        n = self.names.new('guard')
        k = rng.randint(1, 99)
        self.add_shade(pick('{', '{ //the guard is released first'))
        self.shade_level += 1
        self.add_shade('tracing::probe %s = tracing::probe(%d);' % (n, k)) if chance(0.6) else self.add_shade(
            'owned ref tracing::probe %s := new tracing::probe(%d);' % (n, k)
        )
        self.shade_level -= 1
        self.add_python('try:')
        self.inside(rng.randint(1, 3), None)
        self.add_python('finally: TRACE(%d)' % k)
        self.add_shade('}')

    def closure(self):
        """a lambda that is called a few times, with the variables around it"""
        n = self.names.new(pick('work', 'apply', 'visit', 'change', 'compute'))
        pt = [self.scalar() for _ in range(rng.randint(0, 2))]
        ps = [self.names.new(pick('a', 'b', 'x', 'y')) for _ in pt]
        k = rng.random()
        old = self.scope
        rt = self.scalar() if chance(0.75) else None
        plain = [v for v in self.scope.variables if v.plain and v.forms == [v.plain]]
        caps = None
        cells = []
        if k < 0.35 and plain:
            sel = rng.sample(plain, min(len(plain), rng.randint(1, 3)))
            sel = list({v.plain: v for v in sel}.values())
            caps = []
            vs = []
            for v in sel:
                # a `const` stays one in the copy
                if chance(0.5):
                    caps.append(v.plain)
                    q = 'c_%s_%s' % (n, v.plain)
                    cells.append('%s=%s' % (q, v.python))
                    vs.append(Variable(q, v.type, [v.plain], v.can_change))
                else:
                    caps.append('ref ' + v.plain)
                    vs.append(Variable(v.python, v.type, [v.plain], v.can_change))
            inner = Scope(vs, [], [f for f in old.functions if f.receiver is None], old.enums)
        else:
            inner = old.child()
        for (t, p) in zip(pt, ps):
            inner.variables.append(Variable('v_' + p, t, [p]))
        own = chance(0.3)
        typ = 'ref func(%s)%s' % (', '.join(pt), ' -> ' + rt if rt else '')
        head = '%s(%s)%s {' % (
            '' if caps is None else '[' + ', '.join(caps) + ']',
            ', '.join(('%s %s' % x for x in zip(pt, ps))),
            ' -> ' + rt if rt else ''
        )
        if own and caps is None:
            self.add_shade('owned %s %s := %s' % (typ, n, head))
        else:
            self.add_shade(
                'var %s := %s' % (n, head) if not own and chance(0.3) else '%s%s %s := %s' % (
                    'owned ' if own else '',
                    typ,
                    n,
                    head
                )
            )
        for c in cells:
            self.add_python(c)
        self.add_python('def f_%s(%s):' % (n, ', '.join(('v_' + p for p in ps))))
        mark = len(self.python)
        self.add_python('    OUTER_%d()' % mark)
        keep = (self.result_type, self.loop)
        (self.result_type, self.loop) = (rt, 0)
        self.scope = inner

        def tail():
            for _ in range(rng.randint(1, 2)):
                self.statement(simple=True)
            if rt:
                e = self.e(rt, 2, True)
                self.add_shade('return %s;' % e.shade)
                self.add_python('return %s' % e.python)
        self.inside(0, None, tail)
        (self.result_type, self.loop) = keep
        self.scope = old
        self.add_shade('};')
        f = Function(n, 'f_' + n, pt, rt or 'none', receiver='closure')
        self.scope.functions.append(f)
        for _ in range(rng.randint(1, 2)):
            c = ExpressionWriter(self.scope).call_of(f, 1)
            t = [x for x in self.scope.variables if x.can_change and x.type == rt]
            if t and chance(0.8):
                v = rng.choice(t)
                self.add_shade('%s = %s;' % (rng.choice(v.forms), c.shade))
                self.add_python('%s=%s' % (v.python, c.python))
            else:
                self.add_shade(c.shade + ';')
                self.add_python(c.python)

    def known(self, a, mark):
        import re
        return a in self.py_params or any(
            (
                re.search(
                    '(?:^\\s*|: |for |,)%s(?:,\\w+)?(?:=| in )' % re.escape(a),
                    l
                ) for l in self.python[:mark - 1] + [x for x in self.python[:mark]]
            )
        )
    py_params = ()

    def record_call(self):
        c = [f for f in self.scope.functions if f.receiver]
        if not c:
            return self.assign()
        f = rng.choice(c)
        x = ExpressionWriter(self.scope).call_of(f, 1)
        if x is None:
            return self.assign()
        if f.result_type in SCALARS:
            t = [v for v in self.scope.variables if v.can_change and v.type == f.result_type and v.plain]
            if t:
                v = rng.choice(t)
                self.add_shade('%s = %s;' % (v.plain, x.shade))
                self.add_python('%s=%s' % (v.python, x.python))
                return
        self.add_shade(x.shade + ';')
        self.add_python(x.python)

    def statement(self, simple=False):
        k = rng.random()
        if simple or self.depth >= 3:
            return self.assign() if k < 0.75 or self.depth >= 4 else self.record_call() if k < 0.85 else self.branch() if self.depth < 4 else self.assign()
        if k < 0.2:
            self.declare()
        elif k < 0.27:
            self.alias()
        elif k < 0.33:
            self.new_array()
        elif k < 0.52:
            self.assign()
        elif k < 0.6:
            self.record_call()
        elif k < 0.7:
            self.branch()
        elif k < 0.8 and self.loop < 2:
            self.repeat()
        elif k < 0.86:
            self.leave()
        elif k < 0.91:
            self.guard()
        elif k < 0.97:
            self.closure()
        else:
            for o in self.extra or [self.assign]:
                o()


def as_argument(e):
    return '(%s)' % e.shade if '<' in e.shade and '"' not in e.shade else e.shade


def typed(e):
    return e.shade


def bind_outer(py):
    """a function inside another one in Python must name the variables of the outer one that it changes. Every name is unique inside a function."""
    lines = py.split('\n')
    marks = {}

    def own(node):
        names = set()
        inner = []
        todo = list(ast.iter_child_nodes(node))
        while todo:
            x = todo.pop()
            if isinstance(x, ast.FunctionDef):
                inner.append(x)
                continue
            if isinstance(x, ast.arg):
                names.add(x.arg)
            if isinstance(x, ast.Name) and isinstance(x.ctx, ast.Store):
                names.add(x.id)
            if isinstance(x, ast.Call) and isinstance(x.func, ast.Name) and x.func.id.startswith('OUTER_'):
                marks[id(node)] = x.lineno - 1
            if not isinstance(x, (ast.ListComp, ast.GeneratorExp, ast.Lambda)):
                todo += list(ast.iter_child_nodes(x))
        return (names, inner)

    def visit(node, outer):
        (names, inner) = own(node)
        params = {x.arg for x in node.args.args} if isinstance(node, ast.FunctionDef) else set()
        if id(node) in marks:
            free = sorted(names - params & outer)
            i = marks[id(node)]
            l = lines[i]
            lines[i] = l[:len(l) - len(l.lstrip())] + ('nonlocal ' + ','.join(free) if free else 'pass')
        deeper = outer | names | params if isinstance(node, ast.FunctionDef) else outer
        for x in inner:
            visit(x, deeper)
        for x in ast.iter_child_nodes(node):
            if isinstance(node, ast.Module) and isinstance(x, ast.ClassDef):
                visit(x, outer)
    visit(ast.parse(py), set())
    return '\n'.join(lines)
