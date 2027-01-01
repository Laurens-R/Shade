"""Writes ../../large_program.shade: the parts that are written by hand, and modules that this program puts together.

The same seed always gives the same program. See ../readme.md."""

import argparse
import pathlib
import re
import sys

sys.dont_write_bytecode = True

import families
from families.common import Now
from families.data import make_entity
from expressions import Function
from literals import chance, rng
from modules import Module, make_enum, make_function, make_record

FOLDER = pathlib.Path(__file__).resolve().parent.parent

# In this order: every part can use the modules of the parts before it.
WRITTEN_PARTS = ['foundation', 'foundation_tests', 'languages_and_ledgers', 'scheduler_and_lifetimes', 'oddities', 'program_state_and_c', 'rarities', 'simd', 'aliases']

# Some checks in the written parts are in a function or loop that runs more than once. This is how many more of them run than there are in the text.
REPEATED_CHECKS = 49

MODULE_NAMES = """
airport aquarium bakery barracks boatyard brewery cannery cathedral cinema clinic courthouse creamery dairy depot distillery embassy factory farmstead
ferry_dock firehouse foundry gallery garage glassworks granary greenhouse gymnasium hangar hospital hotel kennel laboratory laundry library lighthouse
lumberyard marina market monastery museum nursery observatory opera orchard paper_mill pharmacy pier planetarium post_office pottery power_station
printshop quarry ranch refinery reservoir restaurant sawmill school shipyard silo smithy stable stadium studio subway tannery tavern theater
toll_house treasury university vineyard warehouse watchtower waterworks windmill workshop zoo carpentry ropeworks saltworks mint_house bookshop tailor
weavery chapel cooperage icehouse
""".split()

GENERATED_COMMENT = '''
// Everything above is written by hand. The modules from here on were put together by a script, which chose how to combine
// the parts of the language, and worked out each expected value with ordinary arithmetic while it wrote the code.
// If a check fails, look at the specification first: the expected value may be wrong as well.
'''

ENDING = '''
// Runs after every statement above.
func main() {
    if (report::is_complete(%d)) {
        print("all checks passed");
        return;
    }

    print(report::passed + " checks passed, and " + report::failed + " failed");
    exit 1;
}
'''


def add_comment(module, text):
    if chance(0.75):
        rare = '/* %s /* This comment has another one inside. */ */' if chance(0.1) else '// %s'
        module.add('', rng.choice(['// %s', '//%s', '/* %s */', rare]) % text)


def get_indent(line):
    return len(line) - len(line.lstrip())


def restyle(lines, style):
    """The same code in the layout of another author."""
    result = []

    for line in lines:
        if style == 'braces below':
            start = re.match(r'^(\s*)((?:private )?(?:func|struct|module|enum|if|while|for|foreach|constructor|destructor)\b.*) \{$', line)
            other = re.match(r'^(\s*)\} (else\b.*) \{$', line)

            if start:
                result += [start[1] + start[2], start[1] + '{']
                continue

            if other:
                result += [other[1] + '}', other[1] + other[2], other[1] + '{']
                continue
        elif style == 'two spaces':
            line = ' ' * (get_indent(line) // 2) + line.lstrip()
        elif style == 'tabs':
            line = '\t' * (get_indent(line) // 4) + ' ' * (get_indent(line) % 4) + line.lstrip()
        elif style == 'tight':
            line = re.sub(r'^(\s*(?:\} else )?(?:if|while|for|foreach)) \(', r'\1(', line)
            line = re.sub(r'\) \{$', '){', line)
        elif style == 'wide':
            line = re.sub(r'^(\s*report::same)\((.*)\);$', r'\1( \2 );', line)

        result.append(line)

    return result


def add_family(module, family, entity):
    """Adds a family with its comment, and returns the entity for the next one."""
    start = len(module.lines)
    add_comment(module, families.COMMENTS[family])
    after_comment = len(module.lines)

    if family in families.WITH_DATA:
        if entity is None or chance(0.3):
            entity = make_entity(module) or entity
        is_added = entity and family(module, entity)
    else:
        is_added = family(module)

    if not is_added and len(module.lines) == after_comment:
        del module.lines[start:]

    return entity


def write_module(name, index, only):
    """The lines of a module, and the statements at the end of the program that run its tests."""
    module = Module(name, index)
    module.names.used |= set(MODULE_NAMES)
    Now.module = module
    make_enum(module)

    if only:
        plan = [only]
    else:
        plan = ['record'] * rng.randint(1, 2) + ['record with a destructor'] + ['function'] * rng.randint(6, 9)
        plan += rng.sample(families.WITHOUT_DATA, rng.randint(5, 7))
        plan += rng.sample(families.WITH_DATA, rng.randint(1, 3))
        rng.shuffle(plan)
        plan.insert(0, 'record')

    entity = None

    for part in plan:
        if part == 'record':
            make_record(module)
        elif part == 'record with a destructor':
            make_record(module, True)
        elif part == 'function':
            make_function(module)
        else:
            entity = add_family(module, part, entity)

    #the next modules can use what this one has made
    for made in Module.pending:
        (Module.all_funs if isinstance(made, Function) else Module.all_records).append(made)

    Module.pending.clear()
    return add_tests(module)


def add_tests(module):
    """Runs the tests of a module in one of four ways."""
    way = rng.random()
    lines = ['module %s {' % module.name] + (module.lines[1:] if module.lines and not module.lines[0] else module.lines)
    calls = ['%s();' % test for test in module.tests]
    statements = []

    if way < 0.35:
        lines += ['', '    func test() {'] + ['        ' + call for call in calls] + ['    }', '}']
        statements = ['%s::test();' % module.name]
    elif way < 0.55:
        lines += ['', '    // This module tests itself where it is written.'] + ['    ' + call for call in calls] + ['}']
    elif way < 0.75:
        loop = rng.choice(['foreach (ref func() run in tests) { run(); }', 'for (u64 i = 0; i < lengthof(tests); i++) { tests[i](); }'])
        lines += ['', '    func test() {', '        owned (ref func())[] tests := { %s };' % ', '.join(module.tests), '        ' + loop, '    }', '}']
        statements = ['%s::test();' % module.name]
    else:
        lines += ['}']
        statements = [''] + ['%s::%s' % (module.name, call) for call in calls]

    style = rng.choice(['plain', 'plain', 'plain', 'braces below', 'two spaces', 'tabs', 'tight', 'wide'])
    return [''] + restyle(lines, style), statements


def number_checks(text):
    """Gives every check its number, in the place of the `#`."""
    count = 0

    def number(match):
        nonlocal count
        count += 1
        return ', %d%s)' % (count, match[1])

    return re.sub(r', #( ?)\)', number, text), count


def main():
    by_name = {family.__name__: family for family in families.COMMENTS}
    parser = argparse.ArgumentParser(description='Writes the large program that tests the compiler and the runtime.')
    parser.add_argument('--seed', type=int, default=5, help='another number gives another program')
    parser.add_argument('--modules', type=int, default=54, help='at most %d' % len(MODULE_NAMES))
    parser.add_argument('--only', choices=sorted(by_name), help='puts only this family in the modules, to try a new one')
    parser.add_argument('--output', type=pathlib.Path, default=FOLDER.parent / 'large_program.shade')
    options = parser.parse_args()

    if not 0 <= options.modules <= len(MODULE_NAMES):
        parser.error('there are names for %d modules' % len(MODULE_NAMES))

    rng.seed(options.seed)
    lines, statements = [], []

    for index in range(options.modules):
        module_lines, module_statements = write_module(MODULE_NAMES[index], index, by_name.get(options.only))
        lines += module_lines
        statements += module_statements

    written = [(FOLDER / 'written' / (name + '.shade')).read_text(encoding='utf-8') for name in WRITTEN_PARTS]
    text = '\n'.join(part.rstrip('\n') + '\n' for part in written) + GENERATED_COMMENT + '\n'.join(lines + [''] + statements) + '\n'
    text, count = number_checks(text)
    text += ENDING % (count + REPEATED_CHECKS)

    options.output.write_text(text, encoding='utf-8')
    print('%s: %d lines, %d checks' % (options.output, text.count('\n'), count))


if __name__ == '__main__':
    main()
