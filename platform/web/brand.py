"""Write the version and the contact into the page.

usage: brand.py <index.html> <version or ""> <contact or "">
"""
import html
from pathlib import Path
import re
import sys

from config import VERSION

REPOSITORY = "https://github.com/PatrikScully/OpenSpidey"


def replace(page, old, new):
    if page.count(old) != 1:
        raise SystemExit(f"index.html does not have this once: {old}")
    return page.replace(old, new)


def main():
    path, version, contact = Path(sys.argv[1]), sys.argv[2] or "v" + VERSION, sys.argv[3]
    # v0.0.4, or v0.0.4-26-g88f74a67 for a build after the tag
    match = re.fullmatch(r"(v\d+\.\d+\.\d+(?:-(?!\d+-g)[A-Za-z][A-Za-z0-9.]*)?)(?:-\d+-g[0-9a-f]+)?", version)
    if not match:
        raise SystemExit("VERSION has to look like v0.0.4, use git describe --tags")
    page = path.read_text(encoding="utf-8")
    page = replace(page, f'href="{REPOSITORY}/releases">Development version<',
                   f'href="{REPOSITORY}/releases/tag/{match[1]}">{version}<')
    if contact:
        if not re.fullmatch(r"(https://|mailto:)[^\s]+", contact):
            raise SystemExit("CONTACT has to start with https:// or mailto:")
        page = replace(page, f'id="contact" href="{REPOSITORY}/issues"', f'id="contact" href="{html.escape(contact)}"')
    path.write_text(page, encoding="utf-8")


if __name__ == "__main__":
    main()
