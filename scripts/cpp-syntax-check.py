#!/usr/bin/env python3
"""Syntax-check one or more C++ files using the project's compile database.

Usage: python scripts/cpp-syntax-check.py server/path/File.cpp [...]
This avoids running a full build while other work is in progress.
"""
import json
import os
import re
import shlex
import subprocess
import sys


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    database_path = os.path.join(root, ".build", "dev", "compile_commands.json")
    if not os.path.exists(database_path):
        print("compile_commands.json not found; configure the dev preset first")
        return 2
    with open(database_path, "r", encoding="utf-8") as handle:
        database = json.load(handle)

    by_file = {}
    for entry in database:
        by_file[os.path.normcase(os.path.abspath(entry["file"]))] = entry

    failed = False
    template = None
    for entry in database:
        if "/server/" in entry["file"].replace("\\", "/"):
            template = entry
            break
    if template is None:
        print("no server compile command template found")
        return 2

    for argument in sys.argv[1:]:
        target = os.path.normcase(os.path.abspath(argument))
        target_for_command = target.replace("\\", "/")
        entry = by_file.get(target)
        if entry is None:
            command = template["command"].replace(
                template["file"], target_for_command
            )
        else:
            command = entry["command"]
        command = re.sub(r"\s-o\s+\S+\s+-c\s+", " -fsyntax-only ", command)
        command = re.sub(r"\s-c\s+(\S+)\s*$", r" -fsyntax-only \1", command)
        # shell=False: a hostile compile_commands.json must not run shell code.
        argv = shlex.split(command, posix=(os.name != "nt"))
        result = subprocess.run(argv, shell=False, cwd=root)
        if result.returncode != 0:
            failed = True
        else:
            print(f"ok: {argument}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
