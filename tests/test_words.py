"""What is claimed in words must be what was measured."""

import json
import re
from pathlib import Path

ROOT = Path(__file__).parents[1]
MEASURED = json.loads((ROOT / "docs" / "measured.json").read_text())
LAST = MEASURED["ages"][-1]


def words(name: str) -> str:
    return (ROOT / name).read_text().replace("٪", "%")


def test_the_strength_that_is_claimed() -> None:
    for page in map(words, ("README.md", "README.ar.md")):
        assert f"{LAST['games']:,}" in page
        assert f"{100 * LAST['glance']:.0f}%" in page
        assert f"{100 * LAST['think']:.1f}".removesuffix(".0") + "%" in page


def test_every_age_is_in_the_method() -> None:
    method = words("docs/method.md")
    for age in MEASURED["ages"]:
        assert f"| {age['games']:,} | {age['rating']:,} ± {age['unsure']} |" in method


def test_the_endings_that_are_claimed() -> None:
    method = words("docs/method.md")
    total = 0
    for line in (ROOT / "docs" / "endings.jsonl").read_text().splitlines():
        e = json.loads(line)
        total += e["boards"]
        assert f"| {e['mine']} | {e['theirs']} | {e['boards']:,} | {100 * e['won']:.1f}% |" in method
    assert round(total / 1e6) == 64
    assert "64 million" in words("README.md")


def test_links_lead_somewhere() -> None:
    for page in ("README.md", "README.ar.md", "CONTRIBUTING.md", "CREDITS.md", "docs/method.md"):
        at = (ROOT / page).parent
        for to in re.findall(r"\]\((?!https?:|#)([^)#]+)", words(page)):
            assert (at / to).exists(), f"{page} points to {to}"
