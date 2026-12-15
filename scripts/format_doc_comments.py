#!/usr/bin/env python3
"""Expand single-line doxygen comments into the project's multi-line form.

clang-format never restructures comment bodies, so this script enforces the
house style by hand:

    /** @brief Lifecycle states of the framing state machine. */

becomes

    /**
    * @brief Lifecycle states of the framing state machine.
    */

with the continuation stars aligned under the opening slash. Trailing member
comments (///< ...), non-doxygen comments, and already multi-line comments
are left untouched. Output is clang-format-stable (verified in CI-style
--dry-run checks).

Usage: scripts/format_doc_comments.py [--check] [files...]
Without --check, files are rewritten in place. Without file arguments, the
repository's source tree (src/, unit-test/, examples/*/main) is processed.
"""
import argparse
import re
import sys
from pathlib import Path

# A doxygen comment occupying a whole line: indent, /**, content, */.
SINGLE_LINE_DOXYGEN = re.compile(r"^(\s*)/\*\* (.+) \*/$")


def expand(text):
    """Expand single-line doxygen comments in text; return the new text."""
    lines = text.split("\n")
    for index, line in enumerate(lines):
        match = SINGLE_LINE_DOXYGEN.match(line)
        if match:
            indent, content = match.groups()
            lines[index] = (
                f"{indent}/**\n{indent}* {content}\n{indent}*/"
            )
    return "\n".join(lines)


def source_files(arguments):
    """Yield the C/C++ files to process."""
    if arguments:
        yield from (Path(entry) for entry in arguments)
        return
    for directory in ("src", "unit-test", "examples"):
        yield from Path(directory).rglob("*")
    # (filtered to extensions by the caller)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true",
                        help="exit non-zero if any file needs changes")
    parser.add_argument("files", nargs="*", help="files to process")
    arguments = parser.parse_args()

    changed = []
    for path in source_files(arguments.files):
        if path.suffix not in (".h", ".cpp", ".hpp") or not path.is_file():
            continue
        original = path.read_text()
        updated = expand(original)
        if updated != original:
            changed.append(path)
            if not arguments.check:
                path.write_text(updated)

    if arguments.check:
        for path in changed:
            print(f"needs reformatting: {path}")
        return 1 if changed else 0
    for path in changed:
        print(f"expanded doc comments: {path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())