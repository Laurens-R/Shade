"""Rows of data, kept in many ways and visited in many ways."""

import re

from arithmetic import B
from expressions import Expression, Function
from families.common import ROW_NAMES, expressions_with
from literals import chance, lit_float, lit_int, pick, rng, text_of
from modules import Test, family, make_enum
from statements import Names


class Entity:

    def row(self, named=False):
        n = rng.choice(self.free)
        self.free.remove(n)
        q = rng.randint(0, 120)
        w = rng.randint(-80, 400) / 4
        k = rng.choice(self.enum.names)
        a = chance(0.5)
        fs = [
            '%s = "%s"' % (self.n, n),
            '%s = %s' % (self.q, lit_int(q)),
            '%s = %s' % (self.w, lit_float(w)),
            '%s = %s::%s' % (self.k, self.enum.local, k[0]),
            '%s = %s' % (self.a, B(a))
        ]
        if a is False and self.has_default and chance(0.5):
            fs.pop()
        if chance(0.4):
            rng.shuffle(fs)
        return (
            (self.name + ' ' if named else '') + '{ ' + ', '.join(fs) + ' }',
            '%s(%r,%d,%r,%d,%s)' % (self.python, n, q, w, k[1], a)
        )

    def variables(self, x, py='x'):
        return [
            (py + '.n', 'string', x + '.' + self.n),
            (py + '.q', self.qt, [x + '.' + self.q]),
            (py + '.w', 'f64', x + '.' + self.w),
            (py + '.k', 'i32', 'i32(%s.%s)' % (x, self.k)),
            (py + '.a', 'bool', x + '.' + self.a)
        ]


@family
def make_entity(m):
    e = Entity()
    e.enum = make_enum(m)
    e.name = m.names.new(
        pick(
            'shipment',
            'employee',
            'song',
            'city',
            'planet',
            'recipe',
            'invoice',
            'flight',
            'patient',
            'plant',
            'book',
            'engine',
            'lodger',
            'coin',
            'bridge'
        )
    )
    e.python = 'E%d_%s' % (m.index, e.name)
    e.free = list(ROW_NAMES)
    e.n = pick('name', 'title', 'label')
    e.q = pick('amount', 'count_of', 'quantity', 'size', 'pieces')
    e.w = pick('weight', 'price', 'rating', 'level')
    e.k = pick('kind_of', 'state', 'category')
    e.a = pick('is_active', 'is_known', 'is_open')
    e.qt = rng.choice(['i32', 'i32', 'i64', 'u8', 'u32', 'i16', 'u64'])
    fs = [
        'string %s;' % e.n,
        '%s %s;' % (e.qt, e.q),
        'f64 %s;' % e.w,
        '%s %s;' % (e.enum.local, e.k),
        'bool %s%s;' % (e.a, ' = false' if (d := chance(0.5)) else '')
    ]
    e.has_default = d
    rng.shuffle(fs)
    x = expressions_with(
        [
            ('s.n', 'string', [e.n, 'this.' + e.n]),
            ('s.q', e.qt, [e.q, 'this.' + e.q]),
            ('s.w', 'f64', [e.w, 'this.' + e.w]),
            ('s.k', 'i32', ['i32(%s)' % e.k]),
            ('s.a', 'bool', [e.a, 'this.' + e.a])
        ]
    )
    sc = x.gen('i64', 2)
    m.add(
        '',
        'struct %s {' % e.name,
        *['    ' + f for f in fs],
        '',
        '    func text() -> string { return %s + ":" + %s + (%s ? "*" : ""); }' % (e.n, e.q, e.a),
        '    func score() -> i64 { return %s; }' % sc.shade,
        '}'
    )
    m.run(
        'class %s:\n def __init__(s,n,q,w,k,a): s.n,s.q,s.w,s.k,s.a=n,q,w,k,a\n def text(s): return s.n+":"+str(s.q)+("*" if s.a else "")\n def score(s): return %s\n def clone(s): return %s(s.n,s.q,s.w,s.k,s.a)' % (e.python, sc.python, e.python)
    )
    return e

STORES = ['fixed', 'dynamic', 'owned_refs', 'loose_refs', 'list', 'chain', 'table', 'stack_of']


def store(m, e, kind, n):
    """(type of a parameter, whether an element can be changed, type for the declaration)"""
    N = e.name
    if kind == 'fixed':
        return pick(('%s[]' % N, True), ('const %s[]' % N, False), ('%s[%d]' % (N, n), False))
    if kind == 'dynamic':
        return (pick('%s[]', '%s[]', 'const %s[]') % N, None)
    if kind == 'owned_refs':
        return ('const ref %s[]' % N, False)
    if kind == 'loose_refs':
        return ('ref %s[]' % N, True)
    if kind == 'list':
        return ('ref collections::list<%s>' % N, True)
    if kind == 'table':
        return ('ref collections::table<string, %s>' % N, True)
    if kind == 'stack_of':
        return ('ref collections::list<owned ref %s>' % N, True)
    if not getattr(e, 'chain', None):
        e.chain = m.names.new(N + '_link')
        m.add('', 'struct %s { %s value; owned ref %s next := null; }' % (e.chain, N, e.chain))
    return ('ref ' + e.chain, True)


def fill(t, e, kind, v, n):
    rows = [e.row(kind in ('loose_refs', 'table') or chance(0.3)) for _ in range(n)]
    N = e.name
    S = [r[0] for r in rows]
    if kind == 'fixed':
        t.add_shade('%s[%d] %s = { %s };' % (N, n, v, ', '.join(S)))
    elif kind == 'dynamic':
        if chance(0.5):
            t.add_shade(
                'owned %s[] %s := {' % (N, v),
                *['    %s%s' % (s, ',' if i < n - 1 else '') for (i, s) in enumerate(S)],
                '};'
            )
        else:
            t.add_shade(
                'owned %s[] %s := %s[%d];' % (N, v, N, n),
                *['%s[%d] = %s;' % (v, i, s) for (i, s) in enumerate(S)]
            )
    elif kind == 'owned_refs':
        t.add_shade(
            'owned ref %s[] %s := {' % (N, v),
            *['    new %s%s' % (s, ',' if i < n - 1 else '') for (i, s) in enumerate(S)],
            '};'
        )
    elif kind == 'loose_refs':
        ns = [t.names.new(pick('one', 'other', 'first', 'last', 'some')) for _ in S]
        for (a, s) in zip(ns, S):
            t.add_shade('%s %s = %s;' % (N, a, s))
        t.add_shade('owned (ref %s)[] %s := { %s };' % (N, v, ', '.join(ns)))
    elif kind == 'list':
        t.add_shade(
            pick('collections::list<%s> %s;', 'collections::list<%s> %s = { };') % (N, v),
            *['%s.add(%s);' % (v, s) for s in S]
        )
    elif kind == 'stack_of':
        t.add_shade('collections::list<owned ref %s> %s;' % (N, v), *['%s.add(new %s);' % (v, s) for s in S])
    elif kind == 'table':
        t.add_shade(
            'collections::table<string, %s> %s;' % (N, v),
            *['%s.set("%s", %s);' % (v, r[1].split("'")[1], r[0]) for r in rows]
        )
    else:
        t.add_shade('owned ref %s %s := null;' % (e.chain, v))
        for s in reversed(S):
            t.add_shade('%s := new { value = %s, next <- %s };' % (v, s, v))
    t.add_python('%s=[%s]' % (v, ','.join((r[1] for r in rows))))
    return v


def visit(e, kind, items, x, n, can_change, for_lambda=True):
    """(lines before the body, lines after it, the order in Python, whether the body is in a lambda)"""
    N = e.name
    i = pick('i', 'at', 'index')
    C = '' if can_change else 'const '
    k = rng.random()
    order = '%s'
    if kind in ('fixed', 'dynamic', 'owned_refs', 'loose_refs'):
        size = str(n) if kind == 'fixed' and chance(0.5) else 'lengthof(%s)' % items
        if k < 0.35:
            return (['foreach (%sref %s %s in %s) {' % (C, N, x, items)], ['}'], order, False)
        if k < 0.5:
            return (['foreach (var %s in %s) {' % (x, items)], ['}'], order, False)
        if k < 0.65:
            return (
                [
                    'for (u64 %s = 0; %s < %s; %s) {' % (i, i, size, pick('++' + i, i + '++', i + ' += 1')),
                    '    %sref %s %s := %s[%s];' % (C, N, x, items, i)
                ],
                ['}'],
                order,
                False
            )
        if k < 0.8:
            return (
                [
                    'u64 %s = %s;' % (i, size),
                    'while (%s > 0) {' % i,
                    '    --%s;' % i,
                    '    %sref %s %s := %s[%s];' % (C, N, x, items, i)
                ],
                ['}'],
                'reversed(%s)',
                False
            )
        return (
            [
                'for (i32 %s = i32(lengthof(%s)) - 1; %s >= 0; %s--) {' % (i, items, i, i),
                '    %sref %s %s := %s[%s];' % (C, N, x, items, i)
            ],
            ['}'],
            'reversed(%s)',
            False
        )
    if kind in ('list', 'stack_of'):
        if k < 0.45 or not for_lambda or kind != 'list':
            return (
                [
                    'for (u64 %s = 0; %s != %s.size(); %s++) {' % (i, i, items, i),
                    '    ref %s %s := %s.get(%s);' % (N, x, items, i)
                ],
                ['}'],
                order,
                False
            )
        return (['%s.each((ref %s %s) {' % (items, N, x)], ['});'], order, True)
    if kind == 'table':
        return (
            [
                'for (u64 %s = 0; %s < %s.size(); ++%s) {' % (i, i, items, i),
                '    ref %s %s := %s;' % (
                    N,
                    x,
                    '%s.value_at(%s)' % (items, i) if k < 0.5 else '%s.get(%s.key_at(%s))' % (items, items, i)
                )
            ],
            ['}'],
            order,
            False
        )
    return (
        [
            'ref %s %s := %s;' % (e.chain, i, items),
            'while (%s) {' % pick(i, '!(%s :== null)' % i, '%s !== null' % i),
            '    ref %s %s := %s.value;' % (N, x, i),
            '    %s := %s.next;' % (i, i)
        ],
        ['}'],
        order,
        False
    )


@family
def pipeline(m, e):
    kind = rng.choice(STORES)
    n = rng.randint(3, 7)
    e.free = list(ROW_NAMES)
    (typ, change) = store(m, e, kind, n)
    if change is None:
        change = not typ.startswith('const')
    ops = []
    x = pick('x', 'row', 'entry', 'one')
    X = expressions_with(
        e.variables(x),
        [Function(x + '.score', 'x.score', [], 'i64', receiver='row')] if change else [],
        [e.enum]
    )
    for op in rng.sample(
        ['sum', 'count', 'join', 'best', 'any', 'histogram', 'change', 'where', 'average', 'split'],
        rng.randint(3, 5)
    ):
        if op == 'change' and (not change):
            op = 'sum'
        lam = op not in ('any', 'where')
        (pre, post, order, inl) = visit(e, kind, 'items', x, n, change, lam)
        leave = 'return;' if inl else 'continue;'
        fn = m.names.new(
            {
                'sum': pick('total_of', 'sum_up'),
                'count': pick('how_many', 'count_those'),
                'join': pick('list_all', 'as_text'),
                'best': pick('best_of', 'top'),
                'any': pick('has_any', 'is_there'),
                'histogram': 'per_kind',
                'change': pick('raise_all', 'correct'),
                'where': pick('place_of', 'find_first'),
                'average': 'mean',
                'split': 'halves'
            }[op]
        )
        py = 'P%d_%s' % (m.index, fn)
        pred = X.gen('bool', 2)
        order = order % 'items'
        if op == 'sum':
            g = X.gen('i64', 2)
            st = rng.randint(0, 9)
            body = ['if (%s) { %s }' % (pred.shade, leave)] if chance(0.5) else [
                'if (%s) {' % pred.shade,
                '    %s' % leave,
                '}'
            ]
            L = ['i64 result = %d;' % st] + pre + [
                '    ' + b for b in body + [pick('result += %s;', 'result = %s + result;') % g.at(11)]
            ] + post + ['return result;']
            ret = 'i64'
            P = [
                'r=%d' % st,
                'for x in %s:' % order,
                '  if not (%s): r=W("i64",r+(%s))' % (pred.python, g.python),
                'return r'
            ]
        elif op == 'count':
            ret = pick('i32', 'u64', 'u8')
            L = ['%s result%s;' % (ret, pick('', ' = 0'))] + pre + [
                '    if (%s) { %s }' % (pred.shade, pick('result++;', '++result;', 'result += 1;'))
            ] + post + ['return result;']
            P = ['return sum(1 for x in items if %s)' % pred.python]
        elif op == 'join':
            sep = pick(', ', '/', ' + ', '\\n', '; ')
            ret = 'string'
            g = X.gen(pick('string', 'i32', 'f64', 'char'), 1)
            L = ['string result = "";'] + pre + [
                '    result += (result == "" ? "" : "%s") + %s;' % (
                    sep,
                    g.at(11) if g.type != 'char' else '("" + %s)' % g.at(11)
                )
            ] + post + ['return result;']
            P = [
                'r=""',
                'for x in %s: r=CUT(r+("" if r=="" else %r)+%s)' % (order, sep.replace('\\n', '\n'), text_of(g)),
                'return r'
            ]
        elif op == 'best':
            ret = 'string'
            g = X.gen(pick('i64', 'f64', 'string'), 1)
            low = {'i64': 'i64(-9_223_372_036_854_775_807)', 'f64': '-1e300', 'string': '""'}[g.type]
            plow = {'i64': '-9223372036854775807', 'f64': '-1e300', 'string': '""'}[g.type]
            c = pick('>', '>=')
            L = ['string result = "none";', '%s highest = %s;' % (g.type, low)] + pre + [
                '    %s own = %s;' % (g.type, g.shade),
                '    if (own %s highest) {' % c,
                '        highest = own;',
                '        result = %s.%s;' % (x, e.n),
                '    }'
            ] + post + ['return result;']
            P = [
                'r="none"; h=%s' % plow,
                'for x in %s:' % order,
                '  o=%s' % g.python,
                '  if o%sh: h=o; r=x.n' % c,
                'return r'
            ]
        elif op == 'any':
            ret = 'bool'
            L = pre + ['    if (%s) { return true; }' % pred.shade] + post + ['return false;']
            P = ['return any(%s for x in items)' % pred.python]
        elif op == 'where':
            ret = 'i64'
            L = ['i64 place = %s;' % '0'] + pre + [
                '    if (%s) { return place; }' % pred.shade,
                '    %s;' % pick('place++', '++place', 'place += 1')
            ] + post + ['return -1;']
            P = ['for i,x in enumerate(%s):' % order, '  if %s: return i' % pred.python, 'return -1']
        elif op == 'histogram':
            k = len(e.enum.names)
            ret = 'string'
            names = e.enum.names
            L = ['i32[%d] counts;' % k] + pre + [
                '    ' + ('if' if i == 0 else '} else if') + ' (%s.%s == %s::%s) {\n        counts[%d]%s;' % (
                    x,
                    e.k,
                    e.enum.local,
                    a[0],
                    i,
                    pick('++', ' += 1')
                ) for (i, a) in enumerate(names)
            ] + ['    }'] + post + ['return collections::join(counts, "%s");' % pick('-', '|', ' ')]
            vals = [a[1] for a in names]
            firsts = [vals.index(v) for v in vals]
            sep = L[-1].split('"')[1]
            P = [
                'c=[0]*%d' % k,
                'for x in items: c[%r.index(x.k)]+=1' % vals,
                'return %r.join(str(v) for v in c)' % sep
            ]
        elif op == 'change':
            g = X.gen(e.qt, 2, True)
            w = X.gen('f64', 1, True)
            ret = 'string'
            L = ['string result = "";'] + pre + [
                '    %s.%s = %s;' % (x, e.q, g.shade),
                '    %s.%s = %s;' % (x, e.w, w.shade),
                '    if (%s) { %s.%s = !%s.%s; }' % (pred.shade, x, e.a, x, e.a),
                '    result += %s.text() + ";";' % x
            ] + post + ['return result;']
            P = [
                'r=""',
                'for x in %s:' % order,
                '  x.q=%s' % g.python,
                '  x.w=%s' % w.python,
                '  if %s: x.a=not x.a' % pred.python,
                '  r+=x.text()+";"',
                'return CUT(r)'
            ]
        elif op == 'average':
            ret = 'f64'
            g = X.gen('f64', 1)
            L = ['f64 sum = 0;', 'i32 seen;'] + pre + ['    sum += %s;' % g.shade, '    seen++;'] + post + [
                'return seen ? sum / seen : %s;' % pick('0', '0.0', 'f64(seen)')
            ]
            P = ['s=0.0', 'for x in %s: s+=%s' % (order, g.python), 'return FD(s,float(len(items))) if items else 0.0']
        else:
            ret = 'string'
            g = X.gen('i32', 1)
            L = ['collections::pair<string, string> halves = { first = "", second = "" };'] + pre + [
                '    if (%s) { halves.first += %s; } else { halves.second = %s + halves.second; }' % (
                    pred.shade,
                    g.at(12),
                    g.shade if g.level >= 13 else '(' + g.shade + ')'
                )
            ] + post + ['return halves.first + "|" + halves.second;']
            P = [
                'a=b=""',
                'for x in %s:' % order,
                '  if %s: a+=str(%s)' % (pred.python, g.python),
                '  else: b=str(%s)+b' % g.python,
                'return CUT(a+"|"+b)'
            ]
        m.add(
            '',
            '%sfunc %s(%s items) -> %s {' % (pick('', '', '', 'private '), fn, typ, ret),
            *['    ' + l for y in L for l in y.split('\n')],
            '}'
        )
        m.run('def %s(items):\n' % py + '\n'.join(('  ' + p for p in P)))
        ops.append((fn, py, ret))
    t = Test(m, 'of_' + e.name + 's')
    t.names = Names()
    v = fill(t, e, kind, t.names.new(pick('items', 'all', 'stock', 'harbor', 'archive')), n)
    arg_ = v
    for (fn, py, ret) in ops:
        t.check('%s(%s)' % (fn, arg_), '%s(%s)' % (py, v), ret)

    # the same work with the functions of the collections, and a lambda
    if kind in ('dynamic', 'fixed'):
        x = 'x'
        X = expressions_with(e.variables('x'))
        g = X.gen('i64', 1)
        p = X.gen('bool', 2)
        y = X.gen('string', 1)
        f = X.gen(pick('i64', 'f64', 'string'), 1)
        t.add_shade('ref func(%s) -> bool is_wanted := (%s x) -> bool { return %s; };' % (e.name, e.name, p.shade))
        t.add_shade('owned %s[] wanted <- collections::filter(%s, is_wanted);' % (e.name, v))
        t.add_python('wanted=[x.clone() for x in %s if %s]' % (v, p.python))
        t.check('lengthof(wanted)', 'len(wanted)', 'u64')
        t.check(
            'collections::reduce(%s, i64(1), (i64 sum, %s x) -> i64 { return sum + %s; })' % (v, e.name, g.at(11)),
            '__import__("functools").reduce(lambda s,x: W("i64",s+%s),%s,1)' % (g.python, v),
            'i64'
        )
        t.check(
            'collections::join(collections::map(wanted, (%s x) -> string { return %s; }), "~")' % (e.name, y.shade),
            'CUT("~".join(%s for x in wanted))' % y.python,
            'string'
        )
        c = pick('<', '>')
        t.add_shade(
            'collections::sort(%s, (%s a, %s b) -> bool { return %s; });' % (
                v,
                e.name,
                e.name,
                '%s %s %s' % (rename_variable(f, 'x', 'a').at(8), c, rename_variable(f, 'x', 'b').at(8))
            )
        )
        m.run(
            'def sorter(items):\n for i in range(1,len(items)):\n  j=i\n  while j>0 and key(items[j])%skey(items[j-1]): items[j],items[j-1]=items[j-1],items[j]; j-=1' % c
        )
        m.run('def key(x): return %s' % f.python)
        t.add_python('sorter(%s)' % v)
        t.check(
            'collections::join(collections::map(%s, (%s x) -> string { return x.%s; }), "")' % (v, e.name, e.n),
            '"".join(x.n for x in %s)' % v,
            'string'
        )
    t.done()
    return True


def rename_variable(f, a, b):
    return Expression(re.sub('\\b%s\\.' % a, b + '.', f.shade), f.python, f.type, f.level, f.is_name, f.is_constant)


@family
def records_as_text(m, e):
    (a, b) = pick(('|', ','), (';', ':'), ('#', '/'), ('\\n', '\\t'))
    w = m.names.new(pick('write', 'save', 'pack'))
    r = m.names.new(pick('read', 'load', 'unpack'))
    n = rng.randint(2, 4)
    e.free = list(ROW_NAMES)
    N = e.name
    E = e.enum.local
    (ra, rb) = (a.replace('\\n', '\n').replace('\\t', '\t'), b.replace('\\n', '\n').replace('\\t', '\t'))
    m.add(
        '',
        'func %s(%s%s[] items) -> string {' % (w, pick('', 'const '), N),
        '    string result = "";',
        '',
        *rng.choice(
            [
                [
                    '    foreach (const ref %s x in items) {' % N,
                    "        result += x.%s + '%s' + x.%s + '%s' + i32(x.%s) + '%s' + x.%s + '%s';" % (
                        e.n,
                        b,
                        e.q,
                        b,
                        e.k,
                        b,
                        e.a,
                        a
                    ),
                    '    }'
                ],
                [
                    '    for (u64 i = 0; i < lengthof(items); ++i) {',
                    '        result += items[i].%s + "%s";' % (e.n, b),
                    '        result += items[i].%s + "%s" + i32(items[i].%s) + "%s" + items[i].%s;' % (e.q, b, e.k, b, e.a),
                    '        result += "%s";' % a,
                    '    }'
                ]
            ]
        ),
        '',
        '    return result;',
        '}',
        '',
        'func %s(string source) -> owned %s[] {' % (r, N),
        "    owned string[] rows <- text::split(source, '%s');" % a,
        '    owned %s[] result := %s[lengthof(rows) - 1];' % (N, N),
        '    bool is_valid;',
        '',
        '    for (u64 i = 0; i < lengthof(result); i++) {',
        "        owned string[] parts <- text::split(rows[i], '%s');" % b,
        '        result[i] = {',
        '            %s = parts[0],' % e.n,
        '            %s = %s(text::parse(parts[1], is_valid)),' % (e.q, e.qt),
        '            %s = 0.0,' % e.w,
        '            %s = %s(i32(text::parse(parts[2], is_valid))),' % (e.k, E),
        '            %s = parts[3] == "true"' % e.a,
        '        };',
        '    }',
        '',
        '    return result;',
        '}'
    )
    t = Test(m, 'text_of_' + N)
    t.names = Names()
    fill(t, e, 'dynamic', 'items', n)
    x = t.module.env['items']
    s = ''.join(('%s%s%d%s%d%s%s%s' % (o.n, rb, o.q, rb, o.k, rb, B(o.a), ra) for o in x))
    t.add_shade('const string saved = %s(items);' % w)
    t.known('saved', s, 'string')
    t.add_shade('owned %s[] loaded <- %s(saved);' % (N, r))
    t.known('%s(loaded) == saved' % w, True, 'bool')
    i = rng.randrange(n)
    t.known('loaded[%d].%s' % (i, e.q), x[i].q, e.qt)
    t.known('loaded[%d].text()' % i, m.value('items[%d].text()' % i), 'string')
    c1 = c2 = 0
    ck = 1
    bk = 0
    for ch in s:
        ck = (ck + ord(ch)) % 65521
        bk = (bk + ck) % 65521
    t.known('text::checksum(saved)', bk << 16 | ck, 'u32')
    k = rng.choice(x).n
    t.known('text::index_of(saved, "%s")' % k, s.index(k), 'i64')
    t.known('text::contains(text::replace(saved, "%s", "-"), "%s")' % (k, k), False, 'bool')
    t.done()
    return True
