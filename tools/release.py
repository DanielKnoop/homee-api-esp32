"""Release lokal vorbereiten oder den Stand vor der Freigabe prüfen."""
import argparse
import datetime
import json
import subprocess
from pathlib import Path

from updates import dependencies, semver


def prepare(version, write=False):
    dependencies(None)
    current = json.loads(Path("library.json").read_text())["version"]
    if semver(version) <= semver(current):
        raise ValueError("Die neue Version muss höher sein")
    log = subprocess.check_output(
        ["git", "log", "--no-merges", "--format=- %s", f"v{current}..HEAD"],
        text=True).strip()
    if not log:
        raise ValueError("Keine neuen Commits")
    heading = f"## [{version}] — {datetime.date.today().isoformat()}"
    notes = Path("CHANGELOG.md").read_text()
    if "## [Unreleased]" in notes:
        notes = notes.replace("## [Unreleased]", heading, 1)
    else:
        pos = notes.index("## [")
        notes = notes[:pos] + heading + "\n\n" + log + "\n\n" + notes[pos:]
    changes = {Path("CHANGELOG.md"): notes}
    for path, pattern in [(Path("library.json"), '"version": "{}"'),
                          (Path("library.properties"), "version={}")]:
        old = pattern.format(current)
        text = path.read_text()
        if text.count(old) != 1:
            raise ValueError(f"Version in {path} nicht eindeutig")
        changes[path] = text.replace(old, pattern.format(version))
    print("## [" + notes.split("## [")[1])
    if write:
        for path, content in changes.items():
            path.write_text(content)


def verify(version):
    dependencies(None)
    semver(version)
    if json.loads(Path("library.json").read_text())["version"] != version:
        raise ValueError("Version stimmt nicht mit library.json überein")
    section = Path("CHANGELOG.md").read_text().split("## [")[1]
    if not section.startswith(version + "] — "):
        raise ValueError("Aktueller Changelog-Eintrag fehlt")
    return section.split("\n", 1)[1].strip()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("version")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--write", action="store_true")
    mode.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    if args.verify:
        print(verify(args.version))
    else:
        prepare(args.version, args.write)
