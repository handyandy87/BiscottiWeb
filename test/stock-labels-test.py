"""Check stock labels against the private browser message packs."""

import pathlib
import re
import sys

root = pathlib.Path(__file__).resolve().parents[1]
reference = root.parents[1] / "reference"

packs = reference / "browser-ui/vendor/messages"
base = packs / "US_English.msbt"
if not base.exists():
    print("stock-labels-test: US_English.msbt missing, skipped")
    sys.exit(0)

sys.path.insert(0, str(reference / "tools"))
import msbt

labels = set()
sources = (root / "src").rglob("*")
for path in sorted([*root.glob("*.html"), *sources]):
    if path.suffix not in {".cpp", ".h", ".html"} or "ui" in path.relative_to(root).parts:
        continue
    source = path.read_text()
    labels.update(re.findall(r'\bstockText\(\s*"([^"\n]+)"', source))
    # Tables and templates keep labels until their text is shown.
    labels.update(re.findall(r'"((?:Balloon_|ErrorMessage_|Config_|PageInfo_|StartPage_)[A-Za-z0-9_]+)"', source))
    labels.update(re.findall(r'<!-- (StartPage_[A-Za-z0-9_]+) -->', source))

_, english = msbt.parse(base.read_bytes())
unknown = sorted(labels - english.keys())
for path in sorted(packs.glob("*.msbt")):
    _, pack = msbt.parse(path.read_bytes())
    missing = sorted(labels - pack.keys())
    print(f"{path.stem}: {len(missing)} missing" + (": " + ", ".join(missing) if missing else ""))
if unknown:
    print("stock-labels-test: unknown US English labels: " + ", ".join(unknown))
    sys.exit(1)
print(f"stock-labels-test: {len(labels)} labels passed")
