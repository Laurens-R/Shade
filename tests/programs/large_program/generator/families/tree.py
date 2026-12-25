"""A search tree with its own type of key and value."""

from arithmetic import Rejected
from families.common import ROW_NAMES, expressions_with, shown_text
from literals import chance, lit, pick, rand_value, rng
from modules import Test, family


@family
def tree(m):
    K = rng.choice(['i32', 'string', 'i64', 'char', 'f64', 'u8'])
    V = rng.choice(['string', 'i32', 'i64', 'f64'])
    g = chance(0.6)
    N = m.names.new(pick('branch', 'twig', 'tree_node'))
    T = m.names.new(pick('index_of_all', 'sorted_map', 'directory', 'catalog'))
    (k, v) = ('K', 'V') if g else (K, V)
    G = '<K, V>' if g else ''
    A = '<%s, %s>' % (K, V) if g else ''
    rec = chance(0.5)
    (l, r) = pick(('left', 'right'), ('smaller', 'larger'), ('before', 'after'))
    L = [
        'struct %s%s {' % (N, G),
        '    %s key;' % k,
        '    %s value;' % v,
        '    owned ref %s%s %s := null;' % (N, G, l),
        '    owned ref %s%s %s := null;' % (N, G, r),
        '}',
        '',
        'struct %s%s {' % (T, G),
        '    private owned ref %s%s root := null;' % (N, G),
        '    private u32 count = 0;',
        ''
    ]
    if rec:
        L += [
            '    private func place(ref %s%s at, %s key, %s value) {' % (N, G, k, v),
            '        if (key == at.key) {',
            '            at.value = value;',
            '        } else if (key < at.key) {',
            '            if (at.%s) { place(at.%s, key, value); } else { at.%s := new { key = key, value = value }; count++; }' % (l, l, l),
            '        } else if (at.%s :== null) {' % r,
            '            at.%s := new %s%s { value = value, key = key };' % (r, N, G),
            '            count++;',
            '        } else {',
            '            place(at.%s, key, value);' % r,
            '        }',
            '    }',
            '',
            '    func set(%s key, %s value) -> ref %s%s {' % (k, v, T, G),
            '        if (root) { place(root, key, value); } else { root := new { key = key, value = value }; count = 1; }',
            '        return this;',
            '    }'
        ]
    else:
        L += [
            '    func set(%s key, %s value) -> ref %s%s {' % (k, v, T, G),
            '        if (!root) {',
            '            root := new { key = key, value = value };',
            '            ++count;',
            '            return this;',
            '        }',
            '',
            '        ref %s%s at := root;' % (N, G),
            '',
            '        while (at.key != key) {',
            '            if (key < at.key) {',
            '                if (at.%s :== null) { at.%s := new { key = key, value = value }; ++count; return this; }' % (l, l),
            '                at := at.%s;' % l,
            '            } else {',
            '                if (at.%s :== null) { at.%s := new { key = key, value = value }; ++count; return this; }' % (r, r),
            '                at := at.%s;' % r,
            '            }',
            '        }',
            '',
            '        at.value = value;',
            '        return this;',
            '    }'
        ]
    L += [
        '',
        '    func size() -> u32 { return count; }',
        '',
        '    func find(%s key) -> ref %s {' % (k, v),
        '        ref %s%s at := root;' % (N, G),
        '        while (at && at.key != key) { at := key < at.key ? at.%s : at.%s; }' % (l, r),
        '        if (at :== null) { return null; }',
        '        return at.value;',
        '    }',
        '',
        '    private func walk(ref %s%s at, ref func(%s, ref %s) action) {' % (N, G, k, v),
        '        if (!at) { return; }',
        '        walk(at.%s, action);' % l,
        '        action(at.key, at.value);',
        '        walk(at.%s, action);' % r,
        '    }',
        '',
        '    func each(ref func(%s, ref %s) action) { walk(root, action); }' % (k, v),
        '',
        '    private func depth_of(ref %s%s at) -> i32 {' % (N, G),
        '        return at :== null ? 0 : 1 + collections::largest(depth_of(at.%s), depth_of(at.%s));' % (l, r),
        '    }',
        '',
        '    func depth() -> i32 { return depth_of(root); }',
        '}'
    ]
    m.add('', *L)
    t = Test(m, 'of_' + T)
    nm = pick('tree', 'names', 'things')
    own = chance(0.4)
    t.add_shade('owned ref %s%s %s := new { };' % (T, A, nm) if own else '%s%s %s;' % (T, A, nm))
    keys = []
    d = {}
    order = []

    def put(k_, v_):
        d[k_] = v_
        if k_ not in order:
            order.append(k_)
    chainable = []
    for _ in range(rng.randint(5, 10)):
        a = rand_value(K) if K != 'string' else rng.choice(ROW_NAMES)
        b = rand_value(V)
        chainable.append((a, b))
        put(a, b)
    i = 0
    while i < len(chainable):
        c = rng.randint(1, 3)
        t.add_shade(nm + ''.join(('.set(%s, %s)' % (lit(K, a), lit(V, b)) for (a, b) in chainable[i:i + c])) + ';')
        i += c
    t.known('%s.size()' % nm, len(d), 'u32')

    def dep(ks):
        if not ks:
            return 0
        return 1 + max(dep([x for x in ks[1:] if x < ks[0]]), dep([x for x in ks[1:] if x > ks[0]]))
    t.known('%s.depth()' % nm, dep(order), 'i32')
    q = rng.choice(order)
    t.known('%s.find(%s)' % (nm, lit(K, q)), d[q], V)
    miss = next((x for x in iter(lambda : rand_value(K) if K != 'string' else 'nobody', None) if x not in d))
    t.known('%s.find(%s) :== null' % (nm, lit(K, miss)), True, 'bool')
    x = expressions_with([('v', V, 'value')])
    e = x.gen(V, 1, True)
    t.add_shade('ref %s found := %s.find(%s);' % (V, nm, lit(K, q)))
    nv = rand_value(V)
    t.add_shade('found = %s;' % lit(V, nv))
    d[q] = nv
    t.add_shade(
        'string order = "";',
        '%s.each((%s key, ref %s value) { order += key + %s; value = %s; order += value + ";"; });' % (nm, K, V, '"="', e.shade)
    )
    s = ''
    for a in sorted(d):
        d[a] = eval(e.python, dict(m.env, v=d[a]))
        s += shown_text(K, a) + '=' + shown_text(V, d[a]) + ';'
    if len(s) > 400:
        raise Rejected()
    t.known('order', s, 'string')
    t.done()
    return True
