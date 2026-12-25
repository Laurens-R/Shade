"""Calculations written as text, with a stack."""

from arithmetic import INTS, Rejected
from literals import chance, pick, rng
from modules import Test, family


@family
def postfix(m):
    T = rng.choice(['i64', 'i32', 'f64'])
    f = m.names.new(pick('evaluate', 'calculate', 'work_out'))
    k = rng.random()
    ops = {'+': 'a + b', '-': 'a - b', '*': 'a * b'}
    lines = []
    if k < 0.5:
        body = [
            '            %s b = values.pop();' % T,
            '            %s a = values.pop();' % T,
            '            values.push(word == "+" ? a + b : word == "-" ? a - b : a * b);'
        ]
    else:
        body = [
            '            const %s b = values.pop();' % T,
            '            ref %s a := values.top();' % T,
            "            if (word[0] == '+') { a += b; } else if (word[0] == '-') { a -= b; } else { a *= b; }"
        ]
    m.add(
        '',
        'func %s(string source, ref i32 deepest) -> %s {' % (f, T),
        '    collections::stack<%s> values;' % T,
        '    bool is_number;',
        '',
        "    foreach (string word in text::split(source, ' ')) {",
        '        const i64 number = text::parse(word, is_number);',
        '',
        '        if (is_number) {',
        '            values.push(%s);' % ('number' if T == 'i64' else T + '(number)'),
        '        } else {',
        *body,
        '        }',
        '    }',
        '',
        '    deepest = values.deepest;',
        '    return values.pop();',
        '}'
    )
    t = Test(m, f)
    t.add_shade('i32 depth;')

    def make(d):
        if d == 0 or chance(0.2):
            v = rng.randint(-9, 99)
            return ([str(v)], str(v) if v >= 0 else '(%d)' % v, v)
        (a, b) = (make(d - 1), make(d - 1))
        o = rng.choice('+-*')
        r = eval('%s%s(%s)' % ('(%r)' % a[2], o, b[2]))
        return (a[0] + b[0] + [o], '(%s %s %s)' % (a[1], o, b[1]), r)
    for _ in range(rng.randint(2, 4)):
        (w, inf, v) = make(rng.randint(2, 4))
        if T in INTS and (v < -2 ** 31 or v >= 2 ** 31) or len(w) > 24:
            raise Rejected()
        d = mx = 0
        for q in w:
            if q in '+-*':
                d -= 1
            else:
                d += 1
                mx = max(mx, d)
        if inf.startswith('('):
            inf = inf
        t.known('%s("%s", depth)' % (f, ' '.join(w)), float(v) if T == 'f64' else v, T)
        t.known('depth', mx, 'i32')
    t.done()
    return True
