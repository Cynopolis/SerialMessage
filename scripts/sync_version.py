#!/usr/bin/env python3
"""Sync package-manifest versions with the VERSION file.

The VERSION file is the single source of truth; this script rewrites the
version in every manifest that must match it. Run by the version-sync
GitHub workflow when VERSION changes, or manually after editing VERSION.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main() -> None:
    version = (ROOT / "VERSION").read_text().strip()
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        sys.exit(f"VERSION does not contain a semantic version: {version!r}")

    substitutes = [
        (
            ROOT / "library.json",
            r'("version":\s*)"[^"]*"',
            rf'\1"{version}"',
        ),
        (
            ROOT / "idf_component.yml",
            r"(?m)^version:\s*\S+",
            f"version: {version}",
        ),
        (
            ROOT / "CMakeLists.txt",
            r"(project\(SerialMessage VERSION )[\d.]+",
            rf"\g<1>{version}",
        ),
    ]

    for path, pattern, replacement in substitutes:
        text = path.read_text()
        new_text, count = re.subn(pattern, replacement, text)
        if count == 0:
            sys.exit(f"{path.relative_to(ROOT)}: version pattern not found")
        if new_text != text:
            path.write_text(new_text)
            print(f"synced {path.relative_to(ROOT)} -> {version}")
        else:
            print(f"already in sync: {path.relative_to(ROOT)}")


if __name__ == "__main__":
    main()