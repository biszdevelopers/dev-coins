#!/usr/bin/env python3
"""Find Database::client() calls inside an inTransaction body.

With PostgreSQL the pool hides this. SQLite has one writer connection, so a
call outside the transaction blocks forever while the transaction holds it.
"""
from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
START = re.compile(r"inTransaction\s*\(")
OUTSIDE = re.compile(r"Database::client\s*\(\s*\)")


def matching(text: str, open_index: int) -> int:
    depth = 0
    index = open_index
    while index < len(text):
        char = text[index]
        if char == '"':
            index += 1
            while index < len(text):
                if text[index] == "\\":
                    index += 2
                    continue
                if text[index] == '"':
                    break
                index += 1
        elif char == "'":
            index += 1
            while index < len(text):
                if text[index] == "\\":
                    index += 2
                    continue
                if text[index] == "'":
                    break
                index += 1
        elif char == "(":
            depth += 1
        elif char == ")":
            depth -= 1
            if depth == 0:
                return index
        index += 1
    return -1


def main() -> int:
    problems = []
    for path in sorted((ROOT / "server").rglob("*.cpp")):
        text = path.read_text(encoding="utf-8", errors="replace")
        for match in START.finditer(text):
            open_index = match.end() - 1
            close_index = matching(text, open_index)
            if close_index < 0:
                continue
            body = text[open_index:close_index]
            for call in OUTSIDE.finditer(body):
                line = text.count("\n", 0, open_index + call.start()) + 1
                problems.append((str(path.relative_to(ROOT)), line))
    print(f"client calls inside transactions: {len(problems)}")
    for path, line in problems:
        print(f"{path}:{line}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
