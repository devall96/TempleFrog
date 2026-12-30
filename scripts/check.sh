#!/usr/bin/env bash
# The automatic checks for TempleFrog that need no ROM, BIOS or full build.
#
#   scripts/check.sh          exit status 0: everything passed; 1: something failed
#
# Reads the files git tracks, needs no network, opens no window and writes nothing into the project.
# What it can't judge is named on the last line, NOT CHECKED HERE.
set -u
cd "$(dirname "$0")/.." || exit 1
export PYTHONDONTWRITEBYTECODE=1 LC_ALL=C.UTF-8
python3 -I - <<'PYTHON'
import ast, json, os, re, shutil, subprocess, sys

problems = []
bad = problems.append
names = [n for n in subprocess.run(["git", "ls-files", "-z"], stdout=subprocess.PIPE, check=True).stdout.decode().split("\0") if n and os.path.isfile(n)]
data = {n: open(n, "rb").read() for n in names}
text = {n: d.decode("utf-8", "replace") for n, d in data.items() if b"\0" not in d[:8000]}


def check(title, function):
    before = len(problems)
    function()
    print(("ok    " if len(problems) == before else "FAIL  ") + title)
    for p in problems[before:]:
        print("        " + p)


def game_files():
    """No ROM, BIOS, save, game module or generated game code; no boot logo data from a cartridge header."""
    kind = re.compile(r"\.(gba|agb|gbc|bin|sav|srm|sgm|state\d*|ss\d|replay|dll|so|dylib|exe|zip|7z)$", re.I)
    code = re.compile(r"\bg?f?_?[at]func_0[0-9A-Fa-f]{7}\s*\([^;{]*\)\s*\{|\bram_aot_[0-9]+\s*\([^;{]*\)\s*\{")
    logo = bytes.fromhex("24ffae51699aa221")
    for n in names:
        if kind.search(n) or re.match(r"(roms|bios|saves|native)/", n):
            bad(n + ": a game file or a built file does not belong here")
        if logo in data[n]:
            bad(n + ": holds the boot logo of a cartridge")
        if n in text and code.search(text[n]):
            bad(n + ": holds generated game code")


def personal():
    """No home folder with a user name, private mailbox or private network name."""
    home = re.compile(r"(?<![\w.~}])(?:/home/|/Users/|[A-Za-z]:\\{1,2}Users\\{1,2})([A-Za-z0-9][\w.-]*)")
    nobody = {"runner", "runneradmin", "user", "username", "you", "yourname", "name", "me", "public", "shared"}
    other = re.compile(r"[\w.+-]+@(?:gmail|outlook|hotmail|yahoo|icloud|proton|protonmail|gmx)\.\w+|[\w-]+\.ts\.net\b|\b(?:192\.168|100\.(?:6[4-9]|[7-9]\d|1[01]\d|12[0-7]))\.\d{1,3}\.\d{1,3}\b", re.I)
    for n, t in text.items():
        if n.startswith("third_party/") or "LICENSE" in n or "OFL" in n or n.startswith("THIRD_PARTY"):
            continue
        for m in list(home.finditer(t)) + list(other.finditer(t)):
            if m.re is home and m.group(1).lower() in nobody:
                continue
            bad("%s:%d: something personal (not shown)" % (n, t.count("\n", 0, m.start()) + 1))


def conflicts():
    for n, t in text.items():
        if re.search(r"^(<{7}|>{7}|\|{7}) ", t, re.M):
            bad(n + ": conflict marker")


def version():
    """CMakeLists.txt, README, website and release notes name the same version."""
    m = re.search(r"project\(TempleFrog VERSION (\d+\.\d+\.\d+)", text["CMakeLists.txt"])
    if not m:
        return bad("CMakeLists.txt: no version found")
    v, notes = m.group(1), "docs/release-notes-%s.md" % m.group(1)
    files = ["TempleFrog-%s-windows-x64.zip" % v, "TempleFrog-%s-linux-x86_64.AppImage" % v, "templefrog-%s-macos-arm64.zip" % v]
    for n in (notes, "README.md", "docs/index.html"):
        t = text.get(n)
        if t is None:
            bad(n + " is missing")
            continue
        for f in files:
            if f not in t:
                bad("%s does not name %s" % (n, f))
        for f in set(re.findall(r"(?:TempleFrog|templefrog)-(\d+\.\d+\.\d+)-(?:windows|linux|macos)", t)):
            if f != v:
                bad("%s names a file of version %s" % (n, f))
    if "VERSION " + v not in text["docs/index.html"]:
        bad("docs/index.html does not show version " + v)


def sources():
    for f in set(re.findall(r"(?<![\w/.}])src/[\w/.-]+\.(?:cpp|c|h)\b", text["CMakeLists.txt"])):
        if f not in data:
            bad("CMakeLists.txt names %s, which does not exist" % f)


def links():
    """Pictures and pages the README, the website and the notes point to exist here."""
    for n, t in text.items():
        if not (n == "README.md" or re.match(r"docs/[^/]+\.(md|html)$", n)):
            continue
        for l in re.findall(r"\]\(([^)\s]+)\)|(?:src|href)=\"([^\"]+)\"", t):
            l = (l[0] or l[1]).split("#")[0].split("?")[0]
            if not l or re.match(r"[a-z]+:|//", l) or "$" in l or "'" in l:
                continue
            p = os.path.normpath(os.path.join(os.path.dirname(n), l))
            if not os.path.exists(p):
                bad("%s points to %s, which does not exist" % (n, l))


def syntax():
    for n, t in text.items():
        try:
            if n.endswith(".json"):
                json.loads(t)
            elif n.endswith(".py"):
                ast.parse(t)
            elif n.endswith(".toml") and sys.version_info >= (3, 11):
                import tomllib
                tomllib.loads(t)
            elif n.endswith(".sh"):
                r = subprocess.run(["bash", "-n", n], capture_output=True, text=True)
                if r.returncode:
                    bad(r.stderr.strip()[:200])
        except (ValueError, SyntaxError) as e:
            bad("%s: %s" % (n, e))


check("nothing made from a game", game_files)
check("nothing personal", personal)
check("no conflict markers", conflicts)
check("version: CMakeLists.txt, README, website and release notes agree", version)
check("CMakeLists.txt names no missing source file", sources)
check("links to pictures and pages work", links)
check("shell, Python, JSON and TOML files parse", syntax)
print("\nNOT CHECKED HERE: whether it builds and the game kit works (the GitHub builds do that), the tests of gbarecomp and recomp-ui, how the game plays")
sys.exit(bool(problems))
PYTHON
