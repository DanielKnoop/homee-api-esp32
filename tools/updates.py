"""Vergleiche öffentliche Metadaten ohne fremdes JavaScript auszuführen."""
import argparse
import json
import re
import subprocess
from pathlib import Path

HEADER = Path("src/virtualHomee/homee_defines.h")
CORE = Path("src/virtualHomee/virtualHomee.cpp")
GROUP = re.compile(r"enum (\w+) : uint(8|16|32)_t\n\{\n([^{}]+)\};")
MEMBER = re.compile(r"    (\w+)\s*=\s*(0x[A-F0-9]+|\d+), *(?://.*)?")
LOCAL = {"CANodeProfileUnknown", "CAWarningCodeZWaveJsInstallationStarted",
         "CAWarningCodeZWaveJsInstallationSuccessful", "CAWarningCodeZWaveJsInstallationFailed"}
IGNORED = set("""AttributeElementType CACubeType CAGroupScope CAOperatingMode CAPromptKind
CAPromptStatus CAPromptType CARestrictionLevel CAUserType Gestures LogicType
NotificationActionReceivers NotificationColor NotificationIcon ObjectType TimeConditionDailyType
TimeConditionType TimeFormats TimeTriggerEnd TimeTriggerStart TimeTriggerType WidgetType""".split())
PREFIX = {name: name for name in """CATimeOfDay HomeeMode DashboardGreeting HomeeUpdate
BackupDestination BackupDestinationBitmask HistoryDestination CADiaryEventType CADiaryCauseType
CAPlanType CAPlanEventType CAPlansTemplate CAPlanVariableType""".split()}
PREFIX.update(CAGroupCategory="GroupCategory", Service="Service")
VERSION = r"\d+\.\d+\.\d+"


def fetch(url):
    return subprocess.check_output([
        "curl", "--proto", "=https", "-fsSL", "--compressed", "--retry", "2",
        "--max-time", "60", "--max-filesize", "20000000", url
    ]).decode()


def unique(mapping, key, value):
    if key in mapping:
        raise ValueError(f"Doppelter Name: {key}")
    mapping[key] = value


def parse_web(script):
    blocks = re.findall(r"var ENUMS=\{([^;]+)\};", script)
    if len(blocks) != 1 or not blocks[0].endswith("}"):
        raise ValueError("ENUMS-Format unbekannt")
    groups = {}
    for part in blocks[0][:-1].split("},"):
        name, body = part.split(":{")
        if not re.fullmatch(r"[A-Za-z]\w*", name, re.ASCII):
            raise ValueError("Ungültige Gruppe")
        members = {}
        for pair in body.split(","):
            match = re.fullmatch(r"([A-Za-z]\w*):(\d+)(?:e([0-9]))?", pair, re.ASCII)
            if not match:
                raise ValueError(f"Unbekanntes Zahlenformat in {name}")
            key, number, exponent = match.groups()
            if name in PREFIX:
                key = PREFIX[name] + key[0].upper() + key[1:]
            unique(members, key, int(number) * 10**int(exponent or 0))
        unique(groups, "HomeeService" if name == "Service" else name, members)
    return groups


def local_groups(header):
    groups, names = {}, set()
    for group, bits, body in GROUP.findall(header):
        members = {}
        for line in body.splitlines():
            if not line.strip() or line.strip().startswith("//"):
                continue
            match = MEMBER.fullmatch(line)
            if not match:
                raise ValueError(f"Unbekannte Zeile in {group}: {line}")
            key, number = match.groups()
            if key in names or int(number, 0) >= 2**int(bits):
                raise ValueError(f"Doppelter Name oder Überlauf: {key}")
            names.add(key)
            members[key] = int(number, 0)
        unique(groups, group, members)
    if len(groups) != header.count("\nenum ") or len(groups) < 49 or not LOCAL <= names:
        raise ValueError("Header unvollständig")
    return groups


def sync_enums(header, web):
    local = local_groups(header)
    if web.keys() != local.keys() | IGNORED:
        raise ValueError(f"Gruppen manuell prüfen: {sorted(web.keys() ^ (local.keys() | IGNORED))}")
    additions, review = {}, []
    for group, members in local.items():
        remote = web[group]
        for key, old in members.items():
            if key in LOCAL and key not in remote:
                continue
            if remote.get(key) != old:
                review.append(f"{key}: {old} -> {remote.get(key, 'entfernt')}")
        additions[group] = []
        for key, value in remote.items():
            if key not in members:
                if value in members.values() or list(remote.values()).count(value) > 1:
                    review.append(f"{key}: Wert {value} schon belegt")
                additions[group].append(f"    {key} = {value},\n")
    if review:
        raise ValueError("Manuell prüfen:\n" + "\n".join(review))
    result = GROUP.sub(lambda m: m[0][:-2] + "".join(additions[m[1]]) + "};", header)
    local_groups(result)
    print(f"{len(local)} Gruppen, {sum(map(len, additions.values()))} Ergänzungen")
    return result


def semver(version):
    if not re.fullmatch(VERSION, version):
        raise ValueError(f"Ungültige Version: {version}")
    return tuple(map(int, version.split(".")))


def stable_core(get):
    index = get("https://homee.de/pages/release-notes")
    releases = re.findall(r'"title":\s*"homee Core \| (' + VERSION + ')"', index)
    latest = max(releases, key=semver)
    page = get("https://homee.de/blogs/release-notes/homee-core-" + latest.replace(".", "-"))
    links = set(re.findall(r'href="https://cdn\.update\.hom\.ee/stable/homee_cube_('
                           + VERSION + r')-([0-9a-f]{8})\.tar\.gz"', page))
    if len(links) != 1 or next(iter(links))[0] != latest:
        raise ValueError("Kein eindeutiger passender Stable-Download")
    return "+".join(links.pop())


def sync_core(source, version):
    old, = re.findall(r'this->version = "(' + VERSION + r'\+[0-9a-f]{8})";', source)
    if version != old and semver(version.split("+")[0]) <= semver(old.split("+")[0]):
        raise ValueError(f"Core-Version manuell prüfen: {old} -> {version}")
    print(f"homee Core {old} -> {version}")
    return source.replace(f'this->version = "{old}"', f'this->version = "{version}"')


def dependencies(get):
    manifest, config, readme = map(Path, ("library.json", "platformio.ini", "README.md"))
    raw, ini, docs = (p.read_text() for p in (manifest, config, readme))
    data = json.loads(raw)
    if f"version={data['version']}" not in Path("library.properties").read_text().splitlines():
        raise ValueError("Abweichende Bibliotheksversion")
    for dep in data["dependencies"]:
        owner, name = dep["owner"], dep["name"]
        package = f"{owner}/{name}"
        old = dep.get("version", "")
        spec = package + ("@" + old if old else "")
        if [line.strip() for line in ini.splitlines()].count(spec) != 1:
            raise ValueError(f"Abweichende Abhängigkeit: {spec}")
        if get is None:
            continue
        latest = json.loads(get(f"https://api.registry.platformio.org/v3/packages/{owner}/library/{name}"))["version"]["name"]
        if not old and "-" in latest:
            print(f"{package}: keine stabile Version")
            continue
        semver(latest)
        if old and semver(latest) <= semver(old.removeprefix("^")):
            continue
        new = "^" + latest
        print(f"{package}: {old or 'offen'} -> {new}")
        if old:
            # Keep unrelated formatting intact. Match owner and name together.
            pattern = (r'("owner":\s*"' + re.escape(owner) + r'",\s*"name":\s*"'
                       + re.escape(name) + r'",\s*"version":\s*")' + re.escape(old) + '"')
            raw, count = re.subn(pattern, r'\g<1>' + new + '"', raw)
            if count != 1:
                raise ValueError(f"Manifest prüfen: {package}")
        dep["version"] = new
        ini = ini.replace(spec + "\n", package + "@" + new + "\n")
        repo = "esphome/ESPAsyncTCP" if name == "ESPAsyncTCP-esphome" else package
        marker = f"](https://github.com/{repo})" + (" " + old if old else "")
        if marker not in docs:
            raise ValueError(f"README prüfen: {package}")
        docs = docs.replace(marker, f"](https://github.com/{repo}) {new}")
    if json.loads(raw) != data:
        raw = json.dumps(data, indent=2, ensure_ascii=False) + "\n"
    return {manifest: raw, config: ini, readme: docs}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("mode", choices=["check", "homee", "libraries"])
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    local_groups(HEADER.read_text())
    changes = dependencies(fetch if args.mode == "libraries" else None)
    if args.mode == "homee":
        web = parse_web(fetch("https://my.hom.ee/scripts/app.min.js"))
        changes[HEADER] = sync_enums(HEADER.read_text(), web)
        changes[CORE] = sync_core(CORE.read_text(), stable_core(fetch))
    for path, content in changes.items():
        if path.read_text() != content:
            print(path)
            if args.write:
                path.write_text(content)


if __name__ == "__main__":
    main()
