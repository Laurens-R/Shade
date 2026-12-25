"""Bits, sizes and enums."""

from literals import lit_int, pick, rng
from modules import Test, family


@family
def packed_bits(m):
    k = rng.randint(2, 4)
    w = [rng.randint(2, 15) for _ in range(k)]
    p = m.names.new(pick('pack_bits', 'compress'))
    u = m.names.new(pick('unpack_bits', 'extract'))
    F = m.names.new(pick('permission', 'flags', 'ability'))
    ns = rng.sample(['can_read', 'can_write', 'can_run', 'is_hidden', 'is_shared', 'is_locked'], rng.randint(3, 5))
    B_ = pick('u8', 'u16', 'u32', 'u64')
    m.add(
        '',
        'enum %s %s { none, %s }' % (B_, F, ', '.join(('%s = 1 << %d' % (n, i) for (i, n) in enumerate(ns)))),
        '',
        'func %s(u32[%d] parts) -> u64 {' % (p, k),
        '    const u8[%d] widths = { %s };' % (k, ', '.join(map(str, w))),
        '    u64 result = 0;',
        '    u8 at = 0;',
        '    for (i32 i = 0; i < %d; at += widths[i++]) { result |= u64(parts[i] & ((1 << widths[i]) - 1)) << at; }' % k,
        '    return result;',
        '}',
        '',
        'func %s(u64 bits, i32 index) -> u32 {' % u,
        *[
            '    if (index == %d) { return u32(bits >> %d & 0x%X); }' % (
                i,
                sum(w[:i]),
                (1 << w[i]) - 1
            ) for i in range(k)
        ],
        '    return ~u32(0);',
        '}',
        '',
        'func has(%s all, %s one) -> bool { return %s; }' % (
            B_,
            F,
            pick('(all & %s(one)) != 0' % B_, 'bool(all & %s(one))' % B_, '(all | %s(one)) == all' % B_)
        )
    )
    t = Test(m, p)
    vals = [rng.randint(0, 40000) for _ in w]
    r = 0
    at = 0
    for (v, q) in zip(vals, w):
        r |= (v & (1 << q) - 1) << at
        at += q
    t.add_shade('const u64 bits = %s({ %s });' % (p, ', '.join((lit_int(v) for v in vals))))
    t.known('bits', r, 'u64')
    for i in range(k):
        t.known('%s(bits, %d)' % (u, i), vals[i] & (1 << w[i]) - 1, 'u32')
    t.known('%s(bits, %d)' % (u, k), 2 ** 32 - 1, 'u32')
    have = rng.sample(range(len(ns)), 2)
    t.add_shade('%s mine = %s(%s);' % (B_, B_, ' | '.join(('%s(%s::%s)' % (B_, F, ns[i]) for i in have))))
    for i in range(len(ns)):
        t.known('has(mine, %s::%s)' % (F, ns[i]), i in have, 'bool')
    t.known('mine', sum((1 << i for i in have)), B_)
    TS = {
        'i8': 1,
        'u8': 1,
        'bool': 1,
        'i16': 2,
        'u16': 2,
        'i32': 4,
        'u32': 4,
        'f32': 4,
        'char': 4,
        'i64': 8,
        'u64': 8,
        'f64': 8
    }
    ft = [rng.choice(list(TS)) for _ in range(rng.randint(2, 5))]
    S_ = m.names.new('layout')
    off = 0
    for x in ft:
        s = TS[x]
        off = (off + s - 1) // s * s + s
    al = max((TS[x] for x in ft))
    m.add('', 'struct %s { %s }' % (S_, ' '.join(('%s field_%d;' % (x, i) for (i, x) in enumerate(ft)))))
    sz = (off + al - 1) // al * al
    t.known('sizeof(%s)' % S_, sz, 'u64')
    t.known('sizeof(%s[%d])' % (S_, (j := rng.randint(2, 9))), sz * j, 'u64')
    t.known('sizeof(ref %s) + sizeof(%s)' % (S_, F), 16 + TS[B_], 'u64')
    t.done()
    return True
