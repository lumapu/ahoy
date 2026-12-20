import re
import os
import gzip
import glob
import json
import yaml
import hashlib
import subprocess
from datetime import date
from pathlib import Path
import configparser
from htmlPreprocessorDefines import conv as prepro_conv

pathVersion = "../../version.h"

def arduino_core_version():
    package_dir = env.PioPlatform().get_package_dir("framework-arduinoespressif32")
    if not package_dir:
        return "-"
    header = Path(package_dir) / "cores" / "esp32" / "esp_arduino_version.h"
    if not header.is_file():
        return "-"
    source = header.read_text(encoding="utf-8", errors="replace")
    version = []
    for part in ("MAJOR", "MINOR", "PATCH"):
        match = re.search(r"^\s*#\s*define\s+ESP_ARDUINO_VERSION_" + part + r"\s+(\d+)", source, re.MULTILINE)
        if not match:
            return "-"
        version.append(match.group(1))
    return ".".join(version)


def load_platformio_config():
    config = configparser.ConfigParser(interpolation=None)
    config.optionxform = str

    loaded = []

    if os.path.exists("platformio.ini"):
        config.read("platformio.ini", encoding="utf-8")
        loaded.append("platformio.ini")

    if config.has_section("platformio"):
        extra = config.get("platformio", "extra_configs", fallback="")
        for line in extra.splitlines():
            line = line.strip()
            if not line or line.startswith(("#", ";")):
                continue

            for file in glob.glob(line):
                if os.path.exists(file):
                    config.read(file, encoding="utf-8")
                    loaded.append(file)

    print("\nLoaded configs:")
    for f in loaded:
        print("   ", f)

    return config



def collect_defines():
    defines = set()

    # -------- CPPDEFINES (if present)
    cppdefines = env.get("CPPDEFINES", [])
    for d in cppdefines:
        if isinstance(d, tuple):
            defines.add(str(d[0]).strip())
            defines.add(f"{d[0]}={d[1]}".strip())
        else:
            defines.add(str(d).strip())

    # -------- parse BUILD_FLAGS
    raw = env.get("BUILD_FLAGS", [])
    if isinstance(raw, str):
        raw = raw.split()

    for flag in raw:
        flag = str(flag).strip()
        if flag.startswith("-D"):
            flag = flag[2:].strip()
            defines.add(flag)
            defines.add(flag.split("=")[0].strip())

    return defines



def collect_libs():
    libs = set()

    raw = env.get("LIB_DEPS", [])
    if isinstance(raw, str):
        raw = raw.split()

    for flag in raw:
        flag = str(flag).strip()
        libs.add(flag)

    return libs



def resolve_value(config, section, key, callCnt, seen=None):
    if callCnt == 10:
        return ""

    if seen is None:
        seen = set()

    marker = (section, key)
    if marker in seen:
        return ""
    seen.add(marker)

    if not config.has_section(section):
        return ""

    value = config.get(section, key, fallback=None)

    parts = []

    parents = config.get(section, "extends", fallback="")
    if parents:
        for p in parents.split(","):
            p = p.strip()
            if p:
                parts.append(resolve_value(config, p, key, callCnt + 1, seen.copy()))

    def substitute_vars(val):
        if not val:
            return val

        # replace all ${env.X} and ${platformio.X} with values from [env] or [platformio]
        pattern = re.compile(r"\$\{(env|platformio)\.([a-zA-Z0-9_]+)\}")
        while True:
            match = pattern.search(val)
            if not match:
                break
            section_name, var_name = match.group(1), match.group(2)
            repl = config.get(section_name, var_name, fallback="")
            val = val[:match.start()] + repl + val[match.end():]
        return val

    if value:
        parts.append(substitute_vars(value))

    return "\n".join(parts)



def get_build_flags_and_libs():
    config = load_platformio_config()

    # section detection
    env_section = f"env:{env['PIOENV']}"

    # platform detection
    try:
        platform = env.subst("$PIOPLATFORM")
    except:
        platform = ""

    # board detection
    try:
        board = env.subst("$BOARD")
    except:
        board = ""

    # log
    print("\nDetected environment:")
    print("    Environment:", env_section)
    print("    Platform:   ", platform)
    print("    Board:      ", board)

    lib_deps = []

    # --- Library dependencies ---
    raw_libs = resolve_value(config, env_section, "lib_deps", 0)
    lib_deps = [
        l.strip()
        for l in raw_libs.split('\n')
        if l.strip() and not l.startswith(("#", ";"))
    ]

    # log
    print("\nDetected libs:")
    for l in sorted(lib_deps):
        print("   ", l)

    build_flags = set()

    # Add board-specific flags
    board_flags = {
        "lolin_d32": ["ESP32"],
        "lolin_s2_mini": ["ESP32", "ESP32-S2"],
        "lolin_c3_mini": ["ESP32", "ESP32-C3"],
        "esp32-s3-devkitc-1": ["ESP32", "ESP32-S3"]
    }
    for flag in board_flags.get(board, []):
        build_flags.add(flag)

    #
    def _resolve_flags(flag_list, seen_includes=None):
        if seen_includes is None:
            seen_includes = set()

        for f in flag_list:
            f = f.strip()
            if not f:
                continue

            # Strip "-D" prefix so we only keep the define token/value
            if f.startswith("-D"):
                f = f[2:].strip()

            # PlatformIO-style include: ${section.key}
            if f.startswith("${") and f.endswith("}"):
                inner = f[2:-1].strip()
                if "." in inner:
                    sec, key = inner.split(".", 1)

                    # Common case: include another section's build_flags
                    if key == "build_flags":
                        include_id = (sec, key)
                        if include_id in seen_includes:
                            continue
                        seen_includes.add(include_id)
                        included = resolve_value(config, sec, "build_flags", 0)
                        _resolve_flags(included.splitlines(), seen_includes)
                        continue

            # Some projects use bare "section.build_flags" (without ${...})
            if f.endswith(".build_flags"):
                sec = f[:-len(".build_flags")]
                include_id = (sec, "build_flags")
                if include_id in seen_includes:
                    continue
                seen_includes.add(include_id)
                included = resolve_value(config, sec, "build_flags", 0)
                _resolve_flags(included.splitlines(), seen_includes)
                continue

            build_flags.add(f)

    raw_flags = resolve_value(config, env_section, "build_flags", 0)
    _resolve_flags(raw_flags.split('\n'))

    print("\nDetected defines:")
    for d in sorted(build_flags):
        print("   ", d)

    return sorted(build_flags), lib_deps


def get_git_sha():
    try:
        return subprocess.check_output(['git', 'rev-parse', '--short', 'HEAD']).decode('ascii').strip()[:7]
    except subprocess.CalledProcessError:
        return "0000000"


def read_version(path, full=False):
    with open(path, "r") as f:
        content = f.read()

    major = re.search(r'#define\s+VERSION_MAJOR\s+(\d+)', content)
    minor = re.search(r'#define\s+VERSION_MINOR\s+(\d+)', content)
    patch = re.search(r'#define\s+VERSION_PATCH\s+(\d+)', content)
    dev = re.search(r'#define\s+VERSION_DEV\s+(\d+)', content)

    v_major = major.group(1) if major else "0"
    v_minor = minor.group(1) if minor else "0"
    v_patch = patch.group(1) if patch else "0"
    v_dev = dev.group(1) if dev else "0"

    version_parts = [v_major, v_minor, v_patch]
    if int(v_dev) > 0:
        version_parts.append(v_dev)
    version_core = ".".join(version_parts)

    if full:
        today_str = date.today().strftime("%y%m%d")
        version = f"{today_str}_ahoy_{version_core}_{get_git_sha()}"
    else:
        version = version_core

    return version



def parse_lib_dep(dep: str):
    dep = dep.strip()
    name = link = version = ""

    if dep.startswith("http"):
        if "@" in dep:
            link, version = dep.split("@", 1)
        elif "#" in dep:
            link, version = dep.split("#", 1)
        else:
            link = dep
        name = link.rstrip("/").split("/")[-1].replace(".git", "")
    elif "@" in dep:
        left, version = dep.split("@", 1)
        name = left.split("/")[-1].strip()
        link = left.strip()
    else:
        name = dep

    version = version.strip()
    version = version.lstrip("v^")
    return name, link, version



def lib_deps_to_html(lib_deps):
    html = []
    for dep in lib_deps:
        name, link, version = parse_lib_dep(dep)
        html.append(f"<span>{name}</span>")
        html.append(f'<span><a href="{link}" target="_blank" rel="noopener">{link}</a></span>' if link else "<span></span>")
        html.append(f"<span>{version}</span>")
    return "\n".join(html)


def process_html_translations(html_file_path, lib_deps, target_lang="en"):
    html_path = Path(html_file_path)
    yaml_path = html_path.parent / "lang" / f"{html_path.stem}.yaml"
    yaml_general = html_path.parent / "lang/general.yaml"

    html_content = html_parts(html_file_path, lib_deps)

    if not yaml_path.exists():
        if PLACEHOLDER.search(html_content):
            print(f"[Warning] Translation file missing for: {html_path.name}")
        return html_content

    translations = {}
    translationsGeneral = {}
    if yaml_general.exists():
        with open(yaml_general, "r", encoding="utf-8") as f:
            translationsGeneral = yaml.load(f, Loader=yaml.SafeLoader) or {}
            translations.update(translationsGeneral)

    with open(yaml_path, "r", encoding="utf-8") as f:
        specific_translations = yaml.load(f, Loader=yaml.SafeLoader) or {}
        translations.update(specific_translations)

    used_keys = set()
    for key in translationsGeneral:
        used_keys.add(key)

    placeholder_pattern = re.compile(r'\{\#([A-Z0-9_]+)\}')

    def replace_match(match):
        key = match.group(1)
        if key in translations:
            used_keys.add(key)
            # Fallback English
            return translations[key].get(target_lang, translations[key].get("en", ""))
        else:
            print(f"🛑 [Error] '{yaml_path.name}', missing '{key}' for language '{target_lang}'")
            return match.group(0)

    translated_html = placeholder_pattern.sub(replace_match, html_content)

    # check for unused keys
    all_yaml_keys = set(translations.keys())
    unused_keys = all_yaml_keys - used_keys

    if unused_keys and WARN_UNUSED_KEYS:
        print(f"\n⚠️ [Warning] '{yaml_path.name}' found unused keys :")
        for key in unused_keys:
            print(f"  - {key}")

    return translated_html


INCLUDE_PATTERN = re.compile(r"include\(\"(.*?)\"\)|\<include\ssrc\=\"(.*)\"\s\/\>")


def resolve_includes(file, stack=()):
    # Return the lines of "file" with all includes expanded recursively.
    # "stack" holds the include chain and guards against include cycles.
    key = os.path.normpath(file)
    if key in stack:
        return [f"🛑 [ERROR]: include cycle detected at '{file}'\n"]
    stack = stack + (key,)

    with open(file, "r", encoding="utf-8") as f:
        lines = f.readlines()

    resolved = []
    for line in lines:
        match = INCLUDE_PATTERN.search(line)
        if not match:
            resolved.append(line)
            continue

        include_path = match.group(1) or match.group(2)
        print(f"include path: {include_path}")
        if not os.path.exists(include_path):
            resolved.append(f"🛑 [ERROR]: include '{include_path}' not found\n")
            continue

        inc_lines = resolve_includes(include_path, stack)
        if inc_lines and not inc_lines[-1].endswith("\n"):
            inc_lines[-1] += "\n"
        resolved.extend(inc_lines)

    return resolved


def html_parts(file, lib_deps):
    content = "".join(resolve_includes(file))

    version_str = read_version(pathVersion)
    git_link = f'<a target="_blank" href="https://github.com/lumapu/ahoy/commits/{get_git_sha()}">{get_git_sha()} :: {version_str}</a>'

    placeholders = {
        "{#VERSION}": version_str,
        "{#VERSION_FULL}": read_version(pathVersion, full=True),
        "{#VERSION_GIT}": git_link,
        "{#LIBS}": lib_deps_to_html(lib_deps),
        "{#PIO_PLATFORM_VERSION}": str(env.PioPlatform().version),
        "{#ARDUINO_CORE_VERSION}": arduino_core_version()
    }
    for key, val in placeholders.items():
        content = content.replace(key, val)

    #file_type = file.split(".")[1].lower()
    #if file_type == "js":
    #    content = re.sub(r"\/\*.*\*\/\n", "", content, flags=re.DOTALL)
    #    #content = re.sub(r"\n\s+", "\n", content, flags=re.DOTALL)
    #else:
    #    content = re.sub(r"<!--.*?-->\s?", "", content, flags=re.DOTALL)
    #    #content = re.sub(r"\n\s+<", "<", content, flags=re.DOTALL)
    #   #content = re.sub(r"\n\s+", "\n", content, flags=re.DOTALL)

    return content


def write_unchanged(path, content):
    if path.is_file() and path.read_bytes() == content:
        return
    temporary = path.with_suffix(".tmp")
    temporary.write_bytes(content)
    temporary.replace(path)


def write_header(out_dir, filename, content):
    name = filename.replace(".", "_")
    guard = "__" + name.upper() + "_H__"
    out_file = out_dir / (name + ".inc")
    digest = hashlib.sha256(content).hexdigest()
    tag = f'#define {name}_sha256 "\\"{digest}\\""'
    #write_unchanged(out_dir / (name + ".html"), content)
    if out_file.is_file() and tag in out_file.read_text(encoding="ascii"):
        return

    zipped = gzip.compress(content, mtime=0)
    zipped_str = ", ".join(f"0x{b:02x}" for b in zipped)
    header = (
        f"#ifndef {guard}\n#define {guard}\n"
        f"#define {name}_len {len(zipped)}\n{tag}\n"
        f"const uint8_t {name}[] PROGMEM = {{\n{zipped_str}}};\n"
        f"#endif /*{guard}*/\n"
    )
    write_unchanged(out_file, header.encode("ascii"))
    print(f"Updated {out_file} ({len(zipped)} gzip bytes)")


def prepare_asset(in_file, build_flags, lib_deps, target_lang):
    path = Path(in_file)
    if path.suffix in (".html", ".js"):
        content = process_html_translations(in_file, lib_deps, target_lang)
        return "".join(prepro_conv(content.splitlines(keepends=True), build_flags)).encode("utf-8")
    if path.suffix == ".ico":
        return path.read_bytes()
    content = path.read_text(encoding="utf-8")
    if path.suffix == ".css":
        content = re.sub(r"([;}{:])\s+", r"\1", content.replace("\n", ""))
    return content.encode("utf-8")


LANGUAGES = ("en", "de", "fr", "nl")
PLACEHOLDER = re.compile(r"\{#([A-Z0-9_]+)\}")


def multilingual_assets(files, build_flags, lib_deps):
    # ID order depends on the templates only. Pass 1 scans every template with
    # all includes resolved but BEFORE the preprocessor runs, so placeholders in
    # inactive sections (disabled by defines) get an ID as well. IDs and
    # dictionaries are therefore identical for every feature flag combination.
    # Translation-only changes keep the schema, common resources and other
    # languages stable.
    entries = {}
    catalogs = {
        path.stem: yaml.safe_load(path.read_text(encoding="utf-8")) or {}
        for path in Path("lang").glob("*.yaml")
    }
    general = catalogs["general"]
    assets = {}

    def entry_for(path, key):
        # Resolve the catalog entry (scope, key) of a placeholder. A file-specific
        # translation wins over the general one. None if there is no English text.
        specific = catalogs.get(path.stem, {})
        if key in specific:
            scope, values = path.stem, specific
        else:
            scope, values = "general", general
        if key not in values or "en" not in values[key]:
            return None
        return scope, key

    # Pass 1: resolve includes and register the placeholders of ALL sources
    sources = {}
    for file in files:
        path = Path(file)
        if path.suffix not in (".html", ".js"):
            assets[file] = prepare_asset(file, build_flags, lib_deps, "en")
            continue

        # only for warnings and errors of missing / old translations
        prepare_asset(file, build_flags, lib_deps, "en")

        sources[file] = html_parts(file, lib_deps)
        for match in PLACEHOLDER.finditer(sources[file]):
            entry = entry_for(path, match[1])
            if entry is not None:
                entries.setdefault(entry, len(entries))

    # Pass 2: apply the preprocessor and replace the placeholders by their IDs
    for file, raw in sources.items():
        path = Path(file)
        content = "".join(prepro_conv(raw.splitlines(keepends=True), build_flags))

        def marker(match):
            entry = entry_for(path, match[1])
            if entry is None:
                return match[0]
            return f"@{{{entries.setdefault(entry, len(entries))}}}@"

        assets[file] = PLACEHOLDER.sub(marker, content).encode("utf-8")

    schema = hashlib.sha256(json.dumps(list(entries)).encode("ascii")).hexdigest()[:16]
    dictionary_versions = {}
    for lang in LANGUAGES:
        words = []
        for scope, key in entries:
            values = catalogs[scope][key]
            words.append(values.get(lang, values["en"]))
        assets[f"i18n_{lang}.json"] = json.dumps([schema, words], ensure_ascii=False, separators=(",", ":")).encode("utf-8")
        dictionary_versions[lang] = hashlib.sha256(assets[f"i18n_{lang}.json"]).hexdigest()[:16]

    # HTML is revalidated on each navigation. Long-lived CSS/icon URLs need
    # their own content hashes: a translation-only change must not bust CSS.
    version = read_version(pathVersion)
    version_query = f"?v={version}".encode("ascii")
    static_versions = {
        name: hashlib.sha256(content).hexdigest()[:16]
        for name, content in assets.items()
        if name in files and name.endswith((".css", ".ico", ".json"))
    }
    # The server selects the theme, so keep the shared colors.css version.
    static_versions["colors.css"] = f"{version}-web-{schema}"
    return assets


def multilingual_enabled(build_flags):
    for flag in build_flags:
        if flag == "AHOY_MULTILINGUAL":
            return True
    return False


def main():
    build_flags, lib_deps = get_build_flags_and_libs()
    multilingual = multilingual_enabled(build_flags)
    # The project-only include path keeps Arduino and library commands unchanged.
    # .inc avoids adding generated .h paths to PlatformIO's project checksum.
    # Each ENV owns its generated files, including legacy language builds.
    build_dir = Path(env.subst("$BUILD_DIR")).resolve()
    env.AppendUnique(SRC_BUILD_FLAGS=[f'-I"{build_dir.as_posix()}"'])
    out_dir = build_dir / "ahoy_web"
    out_dir.mkdir(parents=True, exist_ok=True)

    lang = env["PIOENV"].rsplit("-", 1)[-1]
    if lang not in LANGUAGES:
        lang = "en"

    os.chdir("./web/html")
    file_types = ("*.html", "*.css", "*.js", "*.ico", "*.json")
    files = sorted(f for pattern in file_types for f in glob.glob(pattern))
    if multilingual:
        assets = multilingual_assets(files, build_flags, lib_deps)
    else:
        assets = {f: prepare_asset(f, build_flags, lib_deps, lang) for f in files}

    if not multilingual:
        for filename in ("i18n_js", *(f"i18n_{lang}_json" for lang in LANGUAGES)):
            (out_dir / f"{filename}.inc").unlink(missing_ok=True)

    for name, content in assets.items():
        write_header(out_dir, name, content)


# SCons injects Import. An ordinary Python import exposes the generator to tests.
try:
    Import
except NameError:
    WARN_UNUSED_KEYS = True
else:
    Import("env")
    WARN_UNUSED_KEYS = ARGUMENTS.get("PIOVERBOSE") == "1"
    print("\n=== convertHtml.py ===")
    main()
