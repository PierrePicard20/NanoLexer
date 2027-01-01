#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2021-2027 Pierre Picard
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generates NanoLexer/UnicodeData.cpp, the tables of the Unicode property classes (\\p{...}) and of the
case-insensitive groups ((?i:...)), from the Unicode Character Database (UCD).

    python tools/generateUnicodeData.py 18.0.0               downloads the UCD files of that version
    python tools/generateUnicodeData.py 18.0.0 --ucd DIR     reads them from DIR (flat, or with the layout of the UCD)

With --output FILE, writes FILE instead of NanoLexer/UnicodeData.cpp (to compare them).

The output depends only on the Unicode version. For a new version, run it, review the diff, run the tests and change the
version given in README.md and docs/USER_DOCUMENTATION.md.
"""

import argparse
import re
import sys
import urllib.request
from pathlib import Path

MAX_CHAR = 0x10FFFF
UCD_URL = "https://www.unicode.org/Public/{version}/ucd/{file}"
OUTPUT = Path(__file__).resolve().parent.parent / "NanoLexer" / "UnicodeData.cpp"

# The binary properties supported, by long name, with the file that lists their code points.
BINARY_PROPERTIES = {
    "Alphabetic": "DerivedCoreProperties.txt",
    "Default_Ignorable_Code_Point": "DerivedCoreProperties.txt",
    "ID_Continue": "DerivedCoreProperties.txt",
    "ID_Start": "DerivedCoreProperties.txt",
    "Lowercase": "DerivedCoreProperties.txt",
    "Noncharacter_Code_Point": "PropList.txt",
    "Uppercase": "DerivedCoreProperties.txt",
    "White_Space": "PropList.txt",
    "XID_Continue": "DerivedCoreProperties.txt",
    "XID_Start": "DerivedCoreProperties.txt",
}
# The properties written \p{Name=Value}, by short name.
VALUED_PROPERTIES = ["gc", "sc", "scx"]
# Computed by UnicodeProperties.cpp, not stored; they share the bare form \p{Name} with the binary properties and the
# General_Category values.
COMPUTED_NAMES = ["Any", "ASCII", "Assigned"]


class Ucd:
    """The UCD files of one version, downloaded or read from a directory."""

    def __init__(self, version, directory):
        self.version = version
        self.directory = directory

    def lines(self, file):
        """The fields of each data line of 'file', without comments."""
        text = self._read(file)
        name = Path(file).stem
        first_line = text.split("\n", 1)[0].strip()
        if first_line != f"# {name}-{self.version}.txt":
            sys.exit(f"{file}: expected version {self.version}, found '{first_line}'")
        for line in text.splitlines():
            line = line.split("#", 1)[0].strip()
            if line:
                yield [field.strip() for field in line.split(";")]

    def _read(self, file):
        if self.directory:
            path = self.directory / file
            if not path.exists():
                path = self.directory / Path(file).name
            return path.read_text(encoding="utf-8")
        with urllib.request.urlopen(UCD_URL.format(version=self.version, file=file), timeout=60) as response:
            return response.read().decode("utf-8")


def normalize(name):
    """Loose matching, as normalize() in UnicodeProperties.cpp."""
    return re.sub(r"[\s_-]", "", name).lower()


def code_points(field):
    first, _, last = field.partition("..")
    return int(first, 16), int(last or first, 16)


def merge(intervals):
    """Sorted, disjoint and not adjacent intervals holding the same code points."""
    result = []
    for first, last in sorted(intervals):
        if result and first <= result[-1][1] + 1:
            result[-1] = (result[-1][0], max(result[-1][1], last))
        else:
            result.append((first, last))
    return result


def complement(intervals):
    result = []
    following = 0
    for first, last in merge(intervals):
        if first > following:
            result.append((following, first - 1))
        following = last + 1
    if following <= MAX_CHAR:
        result.append((following, MAX_CHAR))
    return result


def add_aliases(aliases, names, identifier):
    for name in names:
        key = normalize(name)
        if aliases.setdefault(key, identifier) != identifier:
            sys.exit(f"the names of '{aliases[key]}' and '{identifier}' collide on '{key}'")


def read_model(ucd):
    """The aliases {normalized name: identifier} and the sets {identifier: intervals} of each property."""
    property_names = {names[0]: names for names in ucd.lines("PropertyAliases.txt")}
    value_names = {"gc": {}, "sc": {}}      # short name of the value -> all its names
    for prop, *names in ucd.lines("PropertyValueAliases.txt"):
        if prop in value_names:
            value_names[prop][names[0]] = names

    model = {"properties": {}, "binary": {}, "gc": {}, "sc": {}}
    for short in VALUED_PROPERTIES:
        add_aliases(model["properties"], property_names[short], short)
    binary_files = {}
    for names in property_names.values():
        if names[1] in BINARY_PROPERTIES:
            add_aliases(model["binary"], names, names[1])
            binary_files[names[1]] = BINARY_PROPERTIES[names[1]]
    if binary_files != BINARY_PROPERTIES:
        sys.exit("a binary property is missing from PropertyAliases.txt")
    for prop, values in value_names.items():
        for short, names in values.items():
            add_aliases(model[prop], names, short)

    # \p{Name} takes a General_Category value, a binary property or a computed name: no name may have two meanings
    bare_names = {}
    for identifier in COMPUTED_NAMES:
        add_aliases(bare_names, [identifier], identifier)
    for key, identifier in [*model["binary"].items(), *model["gc"].items()]:
        add_aliases(bare_names, [key], identifier)

    sets = {"binary": {name: [] for name in sorted(BINARY_PROPERTIES)}}
    for file in sorted(set(BINARY_PROPERTIES.values())):
        for points, name, *_ in ucd.lines(file):
            if BINARY_PROPERTIES.get(name) == file:
                sets["binary"][name].append(code_points(points))

    # the groupings (L, LC, M...) are computed by UnicodeProperties.cpp: only the values of the code points are stored
    sets["gc"] = {}
    for points, value in ucd.lines("extracted/DerivedGeneralCategory.txt"):
        sets["gc"].setdefault(value, []).append(code_points(points))
    if merge(i for intervals in sets["gc"].values() for i in intervals) != [(0, MAX_CHAR)]:
        sys.exit("DerivedGeneralCategory.txt does not give a value to every code point")

    # a script without code points (Katakana_Or_Hiragana) is a valid value: an empty set
    sets["sc"] = {short: [] for short in sorted(value_names["sc"])}
    for points, value in ucd.lines("Scripts.txt"):
        sets["sc"][model["sc"][normalize(value)]].append(code_points(points))
    listed = [i for intervals in sets["sc"].values() for i in intervals]
    sets["sc"]["Zzzz"] += complement(listed)        # @missing: 0000..10FFFF; Unknown

    # the extensions replace the script of the code points listed, the others keep their script
    extended = []
    extensions = {short: [] for short in sets["sc"]}
    for points, values in ucd.lines("ScriptExtensions.txt"):
        extended.append(code_points(points))
        for value in values.split():
            extensions[value].append(code_points(points))
    not_extended = complement(extended)
    sets["scx"] = {short: intersect(merge(intervals), not_extended) + extensions[short]
                   for short, intervals in sets["sc"].items()}

    for prop, values in sets.items():
        sets[prop] = {identifier: merge(intervals) for identifier, intervals in sorted(values.items())}
    return model, sets


def read_case_equivalents(ucd):
    """The pairs (code point, other code point with the same simple case folding), sorted. An ASCII and a non-ASCII code
    point are never equivalent (docs/adr/0007-case-insensitivity-separates-ascii.md)."""
    folded = {}     # simple case folding -> the code points that have it
    for point, status, mapping, *_ in ucd.lines("CaseFolding.txt"):
        if status in ("C", "S"):
            target = int(mapping, 16)
            folded.setdefault(target, {target}).add(int(point, 16))
    return sorted((point, other) for points in folded.values() for point in points for other in points
                  if point != other and (point < 0x80) == (other < 0x80))


def intersect(a, b):
    result = []
    i = j = 0
    while i < len(a) and j < len(b):
        first, last = max(a[i][0], b[j][0]), min(a[i][1], b[j][1])
        if first <= last:
            result.append((first, last))
        if a[i][1] < b[j][1]:
            i += 1
        else:
            j += 1
    return result


def write_source(version, model, sets, case_equivalents):
    out = [
        f"// Generated by: python tools/generateUnicodeData.py {version}",
        "// Do not edit: change the script, or run it for another version.",
        "//",
        f"// Unicode version {version}. Derived from the Unicode Character Database,",
        "// (c) Unicode, Inc., https://www.unicode.org/terms_of_use.html",
        "//",
        "// SPDX-FileCopyrightText: 2021-2027 Pierre Picard",
        "// SPDX-FileCopyrightText: 1991-2026 Unicode, Inc.",
        "// SPDX-License-Identifier: GPL-3.0-or-later AND Unicode-3.0",
        "",
        '#include "UnicodeData.h"',
        "",
        "namespace UnicodeData",
        "{",
        f'\tconst char* const version = "{version}";',
        "",
        "\tnamespace",
        "\t{",
    ]
    array_of = {}       # intervals -> name of their array: most scripts have the same set in sc and scx
    tables = {}
    for prop, values in sets.items():
        tables[prop] = []
        for identifier, intervals in values.items():
            if not intervals:
                tables[prop].append(f'{{ "{identifier}", {{}} }}')
                continue
            key = tuple(intervals)
            if key not in array_of:
                array_of[key] = f"{prop}_{identifier}"
                out.append(f"\t\tconstexpr Range {array_of[key]}[] = {{")
                items = [f"{{0x{first:X},0x{last:X}}}," for first, last in intervals]
                out += ["\t\t\t" + "".join(items[i:i + 8]) for i in range(0, len(items), 8)]
                out.append("\t\t};")
            tables[prop].append(f'{{ "{identifier}", {array_of[key]} }}')
    out.append("")
    for prop, entries in tables.items():
        out.append(f"\t\tconstexpr NamedSet {prop}Table[] = {{")
        out += [f"\t\t\t{entry}," for entry in entries]
        out.append("\t\t};")
    for kind, aliases in model.items():
        out.append(f"\t\tconstexpr Alias {kind}AliasTable[] = {{")
        out += [f'\t\t\t{{ "{name}", "{identifier}" }},' for name, identifier in sorted(aliases.items())]
        out.append("\t\t};")
    out.append("\t\tconstexpr CaseEquivalent caseEquivalentTable[] = {")
    items = [f"{{0x{point:X},0x{other:X}}}," for point, other in case_equivalents]
    out += ["\t\t\t" + "".join(items[i:i + 8]) for i in range(0, len(items), 8)]
    out.append("\t\t};")
    out += [
        "\t}",
        "",
        "\tconstinit const std::span<const Alias> propertyAliases = propertiesAliasTable;",
        "\tconstinit const std::span<const Alias> binaryPropertyAliases = binaryAliasTable;",
        "\tconstinit const std::span<const Alias> generalCategoryAliases = gcAliasTable;",
        "\tconstinit const std::span<const Alias> scriptAliases = scAliasTable;",
        "\tconstinit const std::span<const NamedSet> binaryProperties = binaryTable;",
        "\tconstinit const std::span<const NamedSet> generalCategories = gcTable;",
        "\tconstinit const std::span<const NamedSet> scripts = scTable;",
        "\tconstinit const std::span<const NamedSet> scriptExtensions = scxTable;",
        "\tconstinit const std::span<const CaseEquivalent> caseEquivalents = caseEquivalentTable;",
        "}",
        "",
    ]
    return "\n".join(out), sum(len(key) for key in array_of)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("version", help="Unicode version, for example 18.0.0")
    parser.add_argument("--ucd", type=Path, metavar="DIR", help="read the UCD files from DIR instead of downloading them")
    parser.add_argument("--output", type=Path, default=OUTPUT, help="file written (default: NanoLexer/UnicodeData.cpp)")
    arguments = parser.parse_args()

    ucd = Ucd(arguments.version, arguments.ucd)
    source, count = write_source(arguments.version, *read_model(ucd), read_case_equivalents(ucd))
    arguments.output.write_bytes(source.encode("ascii"))
    print(f"{arguments.output}: {count} intervals, {len(source)} bytes")


if __name__ == "__main__":
    main()
