import re
import os
import gzip
import glob
import shutil
import yaml
import hashlib
import subprocess
from datetime import date
from pathlib import Path
import configparser
from htmlPreprocessorDefines import conv as prepro_conv

Import("env")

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

    # -------- CPPDEFINES (wenn vorhanden)
    cppdefines = env.get("CPPDEFINES", [])
    for d in cppdefines:
        if isinstance(d, tuple):
            defines.add(str(d[0]).strip())
            defines.add(f"{d[0]}={d[1]}".strip())
        else:
            defines.add(str(d).strip())

    # -------- BUILD_FLAGS parsen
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

    version_parts = [v_major, v_minor, v_patch, v_dev]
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
    
    if unused_keys:
        print(f"\n⚠️ [Warning] '{yaml_path.name}' found unused keys :")
        for key in unused_keys:
            print(f"  - {key}")

    return translated_html

def html_parts(file, lib_deps):
    with open(file, "r", encoding="utf-8") as f:
        lines = f.readlines()


    processed_lines = []
    placeholder_pattern = re.compile(r"include\(\"(.*?)\"\)|\<include\ssrc\=\"(.*)\"\s\/\>")

    for line in lines:
        match = placeholder_pattern.search(line)

        if match:
            include_path = match.group(1) or match.group(2)
            print(f"include path: {include_path}")
            if os.path.exists(include_path):
                with open(include_path, "r", encoding="utf-8") as inc_f:
                    inc_lines = inc_f.readlines()
                    if inc_lines and not inc_lines[-1].endswith("\n"):
                        inc_lines[-1] += "\n"

                    processed_lines.extend(inc_lines)
            else:
                processed_lines.append(
                    f"🛑 [ERROR]: include '{include_path}' not found\n"
                )
        else:
            processed_lines.append(line)

    content = "".join(processed_lines)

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


def convert_to_header(in_file, build_flags, lib_deps, target_lang):    
    file_type = in_file.split(".")[1].lower()

    content = ""
    if file_type == "css":
        with open(in_file) as f:
            content = f.read()
        content = re.sub(r"(\;|\}|\:|\{)\s+", r'\1', content.replace('\n', ''))
    elif file_type == "html" or file_type == "js":
        content = process_html_translations(in_file, lib_deps, target_lang)
        lines = content.splitlines(keepends=True)
        content = "".join(prepro_conv(lines, build_flags))
    elif file_type == "ico":
        with open(in_file, "rb") as f:
            content_bytes = f.read()
    else:
        with open(in_file) as f:
            content = f.read()
    
    if file_type != "ico":
        content_bytes = content.encode("utf-8")

    define = in_file.split(".")[0].upper()
    define2 = file_type.upper()
    in_file_var = in_file.replace(".", "_")

    out_dir = "html/h" if os.getcwd()[-4:] != "html" else "h"
    Path(out_dir).mkdir(exist_ok=True)
    out_file = f"{out_dir}/{in_file_var}.h"
    tmp_file = f"{out_dir}/tmp/{in_file}"


    sha256_hash = hashlib.sha256(content_bytes).hexdigest()

    # --- Check existing SHA to skip unchanged files ---
    read_sha = "abcdef"  # default to force conversion
    if os.path.exists(out_file):
        with open(out_file, "r") as f:
            old_content = f.read()
            match = re.search(r'_sha256 "\\"([a-fA-F0-9]{64})\\""', old_content)
            if match:
                read_sha = match.group(1)

    if sha256_hash == read_sha:
        print(f"Skipping {out_file} (no change since last compilation)")
        return
    else:
        print(f"Updating {out_file}")
        if os.path.exists(out_file):
            os.remove(out_file)

    with open(tmp_file, "w", encoding="utf-8") as f:
        f.write(content)

    # --- Write new header ---
    with open(out_file, "w") as f:
        f.write(f"#ifndef __{define}_{define2}_H__\n#define __{define}_{define2}_H__\n")
        zipped = gzip.compress(content_bytes, mtime=0)
        zipped_str = ", ".join(f"0x{b:02x}" for b in zipped)
        f.write(f"#define {in_file_var}_len {len(zipped)}\n")
        f.write(f"#define {in_file_var}_sha256 \"\\\"{sha256_hash}\\\"\"\n")
        f.write(f"const uint8_t {in_file_var}[] PROGMEM = {{\n{zipped_str}}};\n")
        f.write(f"#endif /*__{define}_{define2}_H__*/\n")

def main():
    build_flags, lib_deps = get_build_flags_and_libs()

    env_file = "web/html/h/env.txt"
    if os.path.exists(env_file):
        with open(env_file) as f:
            old_env = f.read().strip()
        if old_env != env['PIOENV']:
            shutil.rmtree('web/html/h', ignore_errors=True)

    tmp_dir = "web/html/h/tmp"
    Path(tmp_dir).mkdir(parents=True, exist_ok=True)
    shutil.copyfile("web/html/style.css", f"{tmp_dir}/style.css")

    version_str = read_version("version.h")
    version_file = "web/html/h/version.txt"
    if os.path.exists(version_file):
        with open(version_file) as f:
            old_version = f.read().strip()
        if old_version != version_str:
            shutil.rmtree("h", ignore_errors=True)
    with open(version_file, "w") as f:
        f.write(version_str)
    with open(env_file, "w") as f:
        f.write(env['PIOENV'])

    # Language
    if env['PIOENV'].endswith("-de"):
        lang = "de"
    elif env['PIOENV'].endswith("-fr"):
        lang = "fr"
    elif env['PIOENV'].endswith("-nl"):
        lang = "nl"
    else:
        lang = "en"

    # Process files
    os.chdir('./web/html')
    file_types = ('*.html', '*.css', '*.js', '*.ico', '*.json')
    files = [f for pattern in file_types for f in glob.glob(pattern)]

    for f in files:
        convert_to_header(f, build_flags, lib_deps, lang)

print(f"\n=== convertHtml.py ===")
main()
