"""Every family writes a piece of a program that belongs together, in many variants. A new one is added to one of these lists."""

from families.addresses import addresses
from families.data import pipeline, records_as_text
from families.generic_tools import generic_tools
from families.lanes import lanes
from families.machine import machine
from families.matrix import matrix
from families.owners import owners
from families.packed_bits import packed_bits
from families.postfix import postfix
from families.recursion import recursion
from families.ring import ring
from families.shared_state import shared_state
from families.strategies import strategies
from families.tree import tree

# Called as `family(module)`. A module gets five to seven of these, each at most once.
WITHOUT_DATA = [tree, machine, strategies, matrix, owners, ring, shared_state, postfix, generic_tools, packed_bits, addresses, recursion, lanes]

# Called as `family(module, entity)`, where the entity is a struct with rows of data. A family that occurs more often in the list is chosen more often.
WITH_DATA = [pipeline, pipeline, pipeline, records_as_text]

# The comment above the code in Shade.
COMMENTS = {
    pipeline: 'Rows of data, and the questions that this module asks about them.',
    records_as_text: 'Written as text, and read again.',
    tree: 'A search tree.',
    machine: 'A machine with states that reads one character at a time.',
    strategies: 'Steps that are functions, joined at runtime.',
    matrix: 'Rows and columns.',
    owners: 'Who owns what, and when it is released.',
    ring: 'Only the last few values are kept.',
    shared_state: 'State that is shared by everything that uses this module.',
    postfix: 'Calculations that are written as text.',
    generic_tools: 'Tools for every type.',
    packed_bits: 'Bits, sizes and enums.',
    addresses: 'Addresses, and memory that C copies.',
    recursion: 'Functions that call themselves, or each other.',
    lanes: 'Several numbers at a time.',
}
