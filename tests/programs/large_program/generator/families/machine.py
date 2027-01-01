"""A machine with states, driven by a text."""

from arithmetic import Rejected
from literals import chance, lit_char, pick, rng
from modules import Test, family, make_enum


@family
def machine(m):
    e = make_enum(m)
    S = [a for a in e.names]
    vals = [a[1] for a in S]
    if len(set(vals)) != len(vals):
        raise Rejected()
    n = len(S)
    letters = rng.sample('abcdefgh', rng.randint(2, 4))
    M = m.names.new(pick('machine', 'gate', 'door', 'elevator', 'session'))
    tab = [[rng.randrange(n) for _ in letters] for _ in S]
    p = e.local
    k = rng.random()
    start = rng.randrange(n)

    def c(i):
        return '%s::%s' % (p, S[i][0])
    L = ['struct %s {' % M, '    private %s now = %s;' % (p, c(start)), '    string seen = "";', '    i32 ignored;', '']
    if k < 0.4:
        L += ['    private func number_of(%s state) -> i32 {' % p] + ['        if (state == %s) { return %d; }' % (c(i), i) for i in range(1, n)] + [
            '        return 0;',
            '    }',
            '',
            '    func feed(char event) -> bool {',
            '        i64 column = text::index_of("%s", "" + event);' % ''.join(letters),
            '        if (column < 0) { ignored++; return false; }',
            '        const %s[%d][%d] next = {' % (p, n, len(letters))
        ] + [
            '            { %s }%s' % (
                ', '.join((c(j) for j in row)),
                ',' if i < n - 1 else ''
            ) for (i, row) in enumerate(tab)
        ] + ['        };', '        now = next[number_of(now)][column];']
    elif k < 0.7:
        L += ['    func feed(char event) -> bool {'] + [
            '        %sif (now == %s) {' % ('} else ' if i else '', c(i)) + ''.join(
                (
                    '\n            %sif (event == %s) {\n                now = %s;' % (
                        '} else ' if j else '',
                        lit_char(l),
                        c(tab[i][j])
                    ) for (j, l) in enumerate(letters)
                )
            ) + '\n            } else {\n                ++ignored;\n                return false;\n            }' for i in range(n)
        ] + ['        }']
    else:
        L += [
            '    private func go(%s next) -> bool { now = next; return true; }' % p,
            '',
            '    func feed(char event) -> bool {',
            '        const %s old = now;' % p,
            '        bool is_done = ' + '\n                    || '.join(
                (
                    '(old == %s && event == %s && go(%s))' % (
                        c(i),
                        lit_char(l),
                        c(tab[i][j])
                    ) for i in range(n) for (j, l) in enumerate(letters)
                )
            ) + ';',
            '        if (!is_done) { ignored += 1; return is_done; }'
        ]
    L += [
        '        seen += %s;' % pick('i32(now) + ","', '(now == %s ? "!" : ".") + i32(now)' % c(start)),
        '        return true;',
        '    }',
        '',
        '    func is_in(%s state) -> bool { return now == state; }' % p,
        '}'
    ]
    w = '","' in L[-6]
    m.add('', *[y for x in L for y in x.split('\n')])
    t = Test(m, 'of_' + M)
    now = start
    seen = ''
    ign = 0
    ok = 0
    txt = ''.join(
        (rng.choice(letters + ['x', 'é']) if chance(0.2) else rng.choice(letters) for _ in range(rng.randint(6, 16)))
    )
    for ch in txt:
        if ch in letters:
            now = tab[now][letters.index(ch)]
            ok += 1
            seen += str(vals[now]) + ',' if w else ('!' if now == start else '.') + str(vals[now])
        else:
            ign += 1
    v = pick('it', 'subject', 'one')
    t.add_shade(
        '%s %s;' % (M, v),
        'i32 accepted;',
        *rng.choice(
            [
                ['foreach (char event in "%s") { accepted += %s.feed(event); }' % (txt, v)],
                [
                    'const string events = "%s";' % txt,
                    'for (u64 i = 0; i < lengthof(events); i++) {',
                    '    if (%s.feed(events[i])) { accepted++; }' % v,
                    '}'
                ],
                [
                    'ref func(char) -> bool feed := (char event) -> bool { return %s.feed(event); };' % v,
                    'foreach (var event in "%s") { if (!feed(event)) { continue; } ++accepted; }' % txt
                ]
            ]
        )
    )
    t.known('accepted', ok, 'i32')
    t.known('%s.seen' % v, seen, 'string')
    t.known('%s.ignored' % v, ign, 'i32')
    o = rng.randrange(n)
    t.known('%s.is_in(%s)' % (v, c(o)), o == now, 'bool')
    t.done()
    return True
