"""What several families use."""

from arithmetic import GLOBALS, INTS
from expressions import Expression, ExpressionWriter, Scope, Variable
from literals import rng, text_of

ROW_NAMES = 'amber basil cedar delta ember fjord grape hazel ivory jade kelp lemon maple nectar olive pearl quartz raven slate thyme umber velvet willow zinc'.split()


class Now:
    """the module that is being written"""
    module = None


def expressions_with(vars, funs=(), enums=(), arrs=()):
    """expressions with these variables, and with functions of this and other modules that leave no trace"""
    extra = []
    if Now.module:
        c = [
            f for f in Now.module.functions + Now.module.foreign if f.receiver is None and f.pure and all(
                (isinstance(p, str) for p in f.parameter_types)
            )
        ]
        extra = rng.sample(c, min(3, len(c)))
        enums = list(enums) + rng.sample(Now.module.enums, min(2, len(Now.module.enums)))
    return ExpressionWriter(
        Scope(
            [Variable(p, t, f if isinstance(f, list) else [f]) for (p, t, f) in vars],
            list(arrs),
            list(funs) + extra,
            enums
        )
    )


def shown_text(t, v):
    return eval(text_of(Expression('', 'v', t)), dict(GLOBALS, v=v))


def python_literal(t, v):
    return ('F3(%r)' if t == 'f32' else '(%r)') % v


def rand_small(t):
    return rng.randint(0 if t[0] == 'u' else -40, 40) if t in INTS else rng.randint(-60, 60) / 4
