#!/usr/bin/env python3
"""Audit SQL placeholder usage in the C++ sources.

The SQLite driver binds parameters positionally. Translating `$n` to `?`
is therefore only safe when every statement uses `$1..$N` once each, in
ascending order. This reports violations so they can be fixed by hand.
"""
from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SQL_START = re.compile(r"\b(?:SELECT|INSERT|UPDATE|DELETE|WITH)\b", re.IGNORECASE)
PLACEHOLDER = re.compile(r"\$(\d+)")


def string_literals(text: str):
    """Yield (line, literal) for ordinary C++ string literals."""
    index = 0
    length = len(text)
    while index < length:
        char = text[index]
        if char == '"':
            start = index
            index += 1
            chunk = []
            while index < length:
                if text[index] == "\\" and index + 1 < length:
                    chunk.append(text[index:index + 2])
                    index += 2
                    continue
                if text[index] == '"':
                    break
                chunk.append(text[index])
                index += 1
            yield text.count("\n", 0, start) + 1, "".join(chunk)
        elif text.startswith("//", index):
            newline = text.find("\n", index)
            index = length if newline < 0 else newline + 1
        elif text.startswith("/*", index):
            end = text.find("*/", index + 2)
            index = length if end < 0 else end + 2
        else:
            index += 1


def main() -> int:
    offenders = []
    total = 0
    for path in sorted((ROOT / "server").rglob("*.cpp")):
        text = path.read_text(encoding="utf-8", errors="replace")
        for line, literal in string_literals(text):
            if not SQL_START.search(literal):
                continue
            numbers = [int(value) for value in PLACEHOLDER.findall(literal)]
            if not numbers:
                continue
            total += 1
            seen = set()
            repeated = False
            for number in numbers:
                if number in seen:
                    repeated = True
                seen.add(number)
            ordered = numbers == sorted(numbers)
            contiguous = sorted(seen) == list(range(1, len(seen) + 1))
            if repeated or not ordered or not contiguous:
                offenders.append(
                    (str(path.relative_to(ROOT)), line, repeated, ordered,
                     contiguous, sorted(seen), literal[:120].replace("\n", " "))
                )

    print(f"statements with placeholders: {total}")
    print(f"violations: {len(offenders)}")
    for item in offenders:
        path, line, repeated, ordered, contiguous, seen, preview = item
        flags = []
        if repeated:
            flags.append("repeated")
        if not ordered:
            flags.append("unordered")
        if not contiguous:
            flags.append("non-contiguous")
        print(f"{path}:{line} [{','.join(flags)}] seen={seen} :: {preview}")
    return 1 if offenders else 0


if __name__ == "__main__":
    sys.exit(main())
