"""Functions as values."""

from expressions import Expression
from families.common import expressions_with, python_literal, shown_text
from literals import lit, pick, rand_value, rng
from modules import Test, family


@family
def strategies(m):
    A = rng.choice(['i32', 'i64', 'string', 'f64', 'u32'])
    X = expressions_with([('x', A, 'x')])
    O = m.names.new(pick('operation_table', 'toolbox', 'plan_of_work', 'rule_set'))
    n = rng.randint(3, 5)
    fs = [X.gen(A, 2) for _ in range(n)]
    names = [m.names.new(pick('step', 'rule', 'stage', 'tool')) for _ in range(2)]
    fn = m.names.new('chain_of')
    ad = m.names.new(pick('with_bonus', 'adder', 'maker'))
    s0 = rand_value(A)
    m.add(
        '',
        'func %s(%s x) -> %s { return %s; }' % (names[0], A, A, fs[0].shade),
        'func %s(%s x) -> %s {' % (names[1], A, A),
        '    return %s;' % fs[1].shade,
        '}',
        '',
        'struct %s {' % O,
        '    private collections::list<owned ref func(%s) -> %s> steps;' % (A, A),
        '    string trail = "";',
        '',
        '    func then(owned ref func(%s) -> %s step) -> ref %s { steps.add(<- step); return this; }' % (A, A, O),
        '',
        '    func run(%s x) -> %s {' % (A, A),
        '        for (u64 i = 0; i < steps.size(); ++i) {',
        '            x = steps.get(i)(x);',
        '            trail += x + "/";',
        '        }',
        '        return x;',
        '    }',
        '',
        '    func size() -> i32 { return i32(steps.size()); }',
        '}',
        '',
        'func %s(%s bonus) -> owned ref func(%s) -> %s {' % (ad, A, A, A),
        '    return [bonus](%s x) -> %s { return %s; };' % (A, A, 'x + bonus'),
        '}',
        '',
        'func %s((ref func(%s) -> %s)[] steps, %s x) -> %s {' % (fn, A, A, A, A),
        *rng.choice(
            [
                ['    foreach (ref func(%s) -> %s step in steps) { x = step(x); }' % (A, A), '    return x;'],
                ['    for (u64 i = 0; i < lengthof(steps); ++i) { x = steps[i](x); }', '    return x;']
            ]
        ),
        '}'
    )
    m.run('\n'.join(('def S%d(x): return %s' % (i, f.python) for (i, f) in enumerate(fs))))
    add = Expression('x + bonus', {'string': 'CUT(x+b)', 'f64': 'x+b'}.get(A, 'W(%r,x+b)' % A), A)
    m.run('def SA(x,b): return %s' % add.python)
    b = rand_value(A)
    t = Test(m, 'of_' + O)
    t.add_shade('%s work;' % O)
    nm = 'work'
    seq = []
    for i in range(rng.randint(2, 5)):
        k = rng.randrange(n + 1)
        if k == n:
            seq.append('SA(x,%s)' % python_literal(A, b))
            sh = '%s(%s)' % (ad, lit(A, b))
        elif k < 2:
            seq.append('S%d(x)' % k)
            sh = '[](%s x) -> %s { return %s(x); }' % (A, A, names[k])
        else:
            seq.append('S%d(x)' % k)
            sh = '[](%s x) -> %s { return %s; }' % (A, A, fs[k].shade)
        t.add_shade('%s.then(%s);' % (nm, sh))
    m.run('def run(x):\n t=""\n' + ''.join((' x=%s; t+=TX(%r,x)+"/"\n' % (q, A) for q in seq)) + ' return x,CUT(t)')
    m.env['TX'] = shown_text
    t.add_shade('%s start = %s;' % (A, lit(A, s0)))
    t.add_python('start=%s' % python_literal(A, s0))
    t.add_python('out,trail=run(start)')
    t.known('work.run(start)', m.value('out'), A)
    t.known('work.trail', m.value('trail'), 'string')
    t.known('work.size()', len(seq), 'i32')
    t.add_shade(
        'ref func(%s) -> %s chosen := %s ? %s : %s;' % (
            A,
            A,
            'work.size() > %d' % (j := rng.randint(1, 5)),
            names[0],
            names[1]
        )
    )
    t.known('chosen(start)', m.value('S%d(start)' % (0 if len(seq) > j else 1)), A)
    t.known(
        '%s({ %s, chosen, (%s x) -> %s { return %s; } }, start)' % (fn, names[1], A, A, fs[2].shade),
        m.value('S2(S%d(S1(start)))' % (0 if len(seq) > j else 1)),
        A
    )
    t.done()
    return True
