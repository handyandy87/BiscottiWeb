"""Check Biscotti's text table, source labels, and substitution blanks."""

import ast
import collections
import pathlib
import re
import sys

root = pathlib.Path(__file__).resolve().parents[1] / "src"
# Keep strings intact while removing comments, including URLs inside strings.
string = r'"(?:\\.|[^"\\])*"'
token = re.compile(string + r"|'(?:\\.|[^'\\])*'|//[^\n]*|/\*[\s\S]*?\*/")


def uncomment(source):
    return token.sub(lambda m: " " if m[0].startswith(("//", "/*")) else m[0], source)


def decode(source):
    return "".join(ast.literal_eval(part) for part in re.findall(string, source))


def read_entries(table):
    return [(decode(label), decode(value)) for label, value in re.findall(
        r'\{\s*(' + string + r')\s*,\s*((?:' + string + r'\s*)+)\}', uncomment(table))]


def blanks(text):
    return re.findall(r"%(?:ls|d|0[1-9][0-9]*d|%)", text)


def check(sources, table):
    entries = read_entries(table)
    labels = [label for label, _ in entries]
    used = set()
    for source in sources:
        source = uncomment(source)
        used.update(re.findall(r'\bownText\(\s*"([^"\n]+)"', source))
        used.update(re.findall(r'"(Own_[A-Za-z0-9_]+)"', source))
    errors = []
    if not entries:
        errors.append("empty or unreadable table")
    for label, count in collections.Counter(labels).items():
        if count != 1:
            errors.append("duplicate label: " + label)
    errors.extend("unknown label: " + label for label in sorted(used - set(labels)))
    errors.extend("unused label: " + label for label in sorted(set(labels) - used))
    for label, text in entries:
        at = 0
        while at < len(text):
            if text[at] == "\x0e":
                errors.append("unsupported blank in " + label)
            if text[at] == "%":
                blank = re.match(r"%(?:ls|d|0[1-9][0-9]*d|%)", text[at:])
                if not blank:
                    errors.append("unsupported blank in " + label + ": " + text[at:])
                    break
                at += len(blank[0])
            else:
                at += 1
    return errors, len(entries)


def check_pack(name, table, english):
    entries = read_entries(table)
    local = dict(entries)
    # Reuse the duplicate-label and supported-blank checks without checking source usage.
    errors, count = check([table], table)
    errors.extend("unknown label: " + label for label in sorted(local.keys() - english.keys()))
    if name != "EU_English":
        errors.extend("missing label: " + label for label in sorted(english.keys() - local.keys()))
    for label in sorted(local.keys() & english.keys()):
        if blanks(local[label]) != blanks(english[label]):
            errors.append("blanks differ in " + label)
    return errors, count


def main():
    sources = [path.read_text() for path in sorted(root.iterdir())
               if path.suffix in {".cpp", ".h"} and path.name != "OwnText.h"]
    table = (root / "OwnText.h").read_text(encoding="utf-8")
    errors, count = check(sources, table)
    for error in errors:
        print("own-text-test: " + error)
    if not errors:
        print(f"own-text-test: {count} labels passed")
    english = dict(read_entries(table))
    packs = ("EU_Dutch", "EU_English", "EU_French", "EU_German", "EU_Italian",
             "EU_Portuguese", "EU_Russian", "EU_Spanish", "JP_Japanese", "US_French",
             "US_Portuguese", "US_Spanish")
    for name in packs:
        path = root / "owntext" / (name + ".h")
        if not path.is_file():
            pack_errors, pack_count = ["missing header"], 0
        else:
            pack_errors, pack_count = check_pack(name, path.read_text(encoding="utf-8"), english)
        for error in pack_errors:
            print(f"own-text-test: {name}: {error}")
        result = "failed" if pack_errors else "passed"
        print(f"own-text-test: {name}: {pack_count} labels {result}")
        errors.extend(pack_errors)
    return bool(errors)


if __name__ == "__main__":
    sys.exit(main())
