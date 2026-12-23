"""Write the version, the contact and the visit counter into the page.

usage: brand.py <index.html> <version or ""> <contact or ""> <Analyzati id or "">
"""
import html
from pathlib import Path
import re
import sys

from config import VERSION

REPOSITORY = "https://github.com/PatrikScully/OpenSpidey"

# crossorigin because the page has Cross-Origin-Embedder-Policy: require-corp
ANALYZATI = ('<script data-host="https://app.analyzati.com" data-dnt="false" '
             'src="https://app.analyzati.com/js/script.js?v=1793189645" id="{}" crossorigin="anonymous" async defer></script>')
ANALYZATI_PRIVACY = (
    "No accounts and no cookies. This site counts visits with <a href=\"https://analyzati.com\">Analyzati</a>. "
    "It gets the address of this page, the page you came from, the size of your screen, how long you stay "
    "and some clicks on this page. Like every web server it also sees your IP address and browser.")


def replace(page, old, new):
    if page.count(old) != 1:
        raise SystemExit(f"index.html does not have this once: {old}")
    return page.replace(old, new)


def main():
    path, version, contact = Path(sys.argv[1]), sys.argv[2] or "v" + VERSION, sys.argv[3]
    analyzati = sys.argv[4]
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
    if analyzati:
        if not re.fullmatch(r"[A-Za-z0-9]+", analyzati):
            raise SystemExit("ANALYZATI_ID has only letters and numbers")
        page = replace(page, "</head>", ANALYZATI.format(analyzati) + "\n</head>")
        page = replace(page, "No accounts, no cookies, no tracking.", ANALYZATI_PRIVACY)
    path.write_text(page, encoding="utf-8")


if __name__ == "__main__":
    main()
