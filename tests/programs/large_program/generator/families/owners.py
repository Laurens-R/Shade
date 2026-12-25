"""Who owns what."""

from arithmetic import TRACE, Trail
from literals import chance, lit_int, pick, rng
from modules import Test, family


@family
def owners(m):
    t = Test(m, pick('moving', 'handing_over', 'keeping', 'letting_go'))
    P = m.names.new(pick('lamp', 'key', 'ticket_stub', 'lease'))
    g = m.names.new('give')
    d = m.names.new('drop')
    b = m.names.new('both')
    m.add(
        '',
        'struct %s {' % P,
        '    u32 id;',
        '    constructor(u32 number) { id = number; }',
        '    destructor() { tracing::mark(id); }',
        '}',
        '',
        'private func %s(owned ref %s x) -> owned ref %s { x.id += 100; return x; }' % (g, P, P),
        'private func %s(owned ref %s x) { }' % (d, P),
        'private func %s(owned ref %s x) -> u32 { return x ? x.id : 0; }' % (b, P)
    )
    scopes = [[]]
    n = [0]
    idn = [rng.randint(1, 40)]

    def fresh():
        idn[0] += rng.randint(1, 9)
        return idn[0]

    def live():
        return [v for s in scopes for v in s]

    def name():
        n[0] += 1
        return pick('held', 'kept', 'mine', 'spare') + '_%d' % n[0]

    def rel(x):
        if x is not None:
            TRACE(x)
    ind = 0

    def S(x):
        t.add_shade('    ' * (len(scopes) - 1) + x)

    def close():
        for v in reversed(scopes.pop()):
            if v['k'] == 'one':
                if not v['dead']:
                    rel(v['v'])
            elif v['k'] == 'many':
                for q in reversed(v['v']):
                    rel(q)
            else:
                rel(v['v'])
    for step in range(rng.randint(12, 26)):
        k = rng.random()
        ones = [v for v in live() if v['k'] == 'one']
        ok = [v for v in ones if not v['dead']]
        full = [v for v in ok if v['v'] is not None]
        many = [v for v in live() if v['k'] == 'many']
        if k < 0.16 or not ones:
            i = fresh()
            a = name()
            S('owned ref %s %s := new %s(%d);' % (P, a, P, i))
            scopes[-1].append(dict(k='one', n=a, v=i, dead=False))
        elif k < 0.22:
            i = fresh()
            a = name()
            S('%s %s = %s(%d);' % (P, a, P, i))
            scopes[-1].append(dict(k='value', n=a, v=i))
        elif k < 0.32:
            c = rng.randint(2, 4)
            a = name()
            xs = [fresh() if chance(0.8) else None for _ in range(c)]
            mv = rng.choice(full) if full and chance(0.4) else None
            tx = ['null' if q is None else 'new %s(%d)' % (P, q) for q in xs]
            if mv:
                xs[0] = mv['v']
                tx[0] = '<- ' + mv['n']
                mv['v'] = None
                mv['dead'] = True
            S('owned ref %s[] %s := { %s };' % (P, a, ', '.join(tx)))
            scopes[-1].append(dict(k='many', n=a, v=xs))
        elif k < 0.42 and len(full) > 0 and (len(ones) > 1):
            a = rng.choice(full)
            q = [v for v in ones if v is not a]
            b_ = rng.choice(q)
            S('%s <- %s;' % (b_['n'], a['n']))
            old = None if b_['dead'] else b_['v']
            b_['v'] = a['v']
            b_['dead'] = False
            a['dead'] = True
            a['v'] = None
            rel(old)
        elif k < 0.5:
            a = rng.choice(ones)
            i = fresh()
            S('%s := new %s(%d);' % (a['n'], P, i))
            old = None if a['dead'] else a['v']
            a['v'] = i
            a['dead'] = False
            rel(old)
        elif k < 0.56 and ok:
            a = rng.choice(ok)
            S('%s := null;' % a['n'])
            old = a['v']
            a['v'] = None
            rel(old)
        elif k < 0.64 and full:
            a = rng.choice(full)
            S('%s <- %s(<- %s);' % (a['n'], g, a['n']))
            a['v'] += 100
        elif k < 0.69 and full:
            a = rng.choice(full)
            S('%s(<- %s);' % (d, a['n']))
            rel(a['v'])
            a['v'] = None
            a['dead'] = True
        elif k < 0.74 and full:
            a = rng.choice(full)
            v = a['v']
            a['v'] = None
            a['dead'] = True
            rel(v)
            t.shade.append('    ' + '    ' * (len(scopes) - 1) + 'report::same(%s(<- %s), %d, #);' % (b, a['n'], v))
            t.count += 1
        elif k < 0.8 and many and full:
            a = rng.choice(full)
            c = rng.choice(many)
            j = rng.randrange(len(c['v']))
            S('%s[%d] <- %s;' % (c['n'], j, a['n']))
            old = c['v'][j]
            c['v'][j] = a['v']
            a['v'] = None
            a['dead'] = True
            rel(old)
        elif k < 0.85 and many:
            c = rng.choice(many)
            j = rng.randrange(len(c['v']))
            a = rng.choice(ones)
            S('%s <- %s[%d];' % (a['n'], c['n'], j))
            old = None if a['dead'] else a['v']
            a['v'] = c['v'][j]
            a['dead'] = False
            c['v'][j] = None
            rel(old)
        elif k < 0.88 and many:
            c = rng.choice(many)
            i = fresh()
            S('%s := { new %s(%d), null };' % (c['n'], P, i))
            old = c['v']
            c['v'] = [i, None]
            [rel(q) for q in reversed(old)]
        elif k < 0.94 and len(scopes) < 4:
            S('{')
            scopes.append([])
        elif len(scopes) > 1:
            close()
            S('}')
        if chance(0.25):
            t.shade.append(
                '    ' + '    ' * (len(scopes) - 1) + 'report::same(tracing::restart(), %s, #);' % lit_int(current_trail(), chance(0.3))
            )
            t.count += 1
            Trail.v = 0
    while len(scopes) > 1:
        close()
        S('}')
    t.add_shade('report::same(tracing::restart(), %s, #);' % lit_int(current_trail()))
    Trail.v = 0
    close()
    left = current_trail()

    # what the function itself releases is seen by the one that calls it
    t.shade.append('}')
    m.add('', *t.shade)
    Trail.v = 0
    o = Test(m, 'after_' + t.name[5:])
    o.add_shade('%s();' % t.name)
    o.known('tracing::restart()', left, 'u32')
    o.done()
    return True


def current_trail():
    return Trail.v
