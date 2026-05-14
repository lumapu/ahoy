import re
import os
import gzip
import glob
import shutil
import json
import hashlib
import subprocess
from datetime import date
from pathlib import Path
import configparser
from htmlPreprocessorDefines import conv as prepro_conv

Import("env")



# -----------------------------
# Configuration and Build Flags
# -----------------------------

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

    # # -------- CPPDEFINES (wenn vorhanden)
    # cppdefines = env.get("CPPDEFINES", [])
    # for d in cppdefines:
    #     if isinstance(d, tuple):
    #         libs.add(str(d[0]).strip())
    #         libs.add(f"{d[0]}={d[1]}".strip())
    #     else:
    #         libs.add(str(d).strip())

    # -------- LIB_DEPS parsen
    raw = env.get("LIB_DEPS", [])
    if isinstance(raw, str):
        raw = raw.split()

    for flag in raw:
        flag = str(flag).strip()
        # if flag.startswith("-D"):
            # flag = flag[2:].strip()
        libs.add(flag)
            # libs.add(flag.split("=")[0].strip())

    return libs



def resolve_value(config, section, key, seen=None):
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
                parts.append(resolve_value(config, p, key, seen.copy()))

    # Variablenersetzung für PlatformIO-typische Syntax
    def substitute_vars(val):
        if not val:
            return val

        # Ersetze alle ${env.X} und ${platformio.X} durch die Werte aus [env] oder [platformio]
        import re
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

    # lib_deps
    # libs = collect_libs()

    # # Fallback wenn PlatformIO noch nicht fertig ist
    # if len(libs) < 1:
    #     print("\nFallback: parsing lib_deps from INI")
    #     raw = resolve_value(config, env_section, "lib_deps")
    #     for line in raw.splitlines():
    #         line = line.strip()
    #         # flag = line[2:]
    #         libs.add(line)

    # lib_deps = list(libs)
    lib_deps = []

    # --- Library dependencies ---
    raw_libs = resolve_value(config, env_section, "lib_deps")
    lib_deps = [
        l.strip()
        for l in raw_libs.split('\n')
        if l.strip() and not l.startswith(("#", ";"))
    ]

    # log
    print("\nDetected libs:")
    for l in sorted(lib_deps):
        print("   ", l)

    # # build_flags
    # defines = collect_defines()

    # # Fallback wenn PlatformIO noch nicht fertig ist
    # if len(defines) < 10:
    #     print("Fallback: parsing build_flags from INI")
    #     raw = resolve_value(config, env_section, "build_flags")
    #     for line in raw.splitlines():
    #         line = line.strip()
    #         if line.startswith("-D"):
    #             flag = line[2:]
    #             defines.add(flag)
    #             defines.add(flag.split("=")[0])

    # build_flags = list(defines)

    build_flags = set()

    # Add board-specific flags
    board_flags = {
        # "esp12e": ["ESP8266"],
        # "esp8285": ["ESP8266"],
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
                        included = resolve_value(config, sec, "build_flags")
                        _resolve_flags(included.splitlines(), seen_includes)
                        continue

            # Some projects use bare "section.build_flags" (without ${...})
            if f.endswith(".build_flags"):
                sec = f[:-len(".build_flags")]
                include_id = (sec, "build_flags")
                if include_id in seen_includes:
                    continue
                seen_includes.add(include_id)
                included = resolve_value(config, sec, "build_flags")
                _resolve_flags(included.splitlines(), seen_includes)
                continue

            build_flags.add(f)

    raw_flags = resolve_value(config, env_section, "build_flags")
    _resolve_flags(raw_flags.split('\n'))

    print("\nDetected defines:")
    for d in sorted(build_flags):
        print("   ", d)

    return sorted(build_flags), lib_deps



# -----------------------------
# Version handling
# -----------------------------

def get_git_sha():
    try:
        return subprocess.check_output(['git', 'rev-parse', '--short', 'HEAD']).decode('ascii').strip()[:7]
    except subprocess.CalledProcessError:
        return "0000000"



def read_version(path, full=False):
    with open(path, "r") as f:
        lines = f.readlines()

    version = ""
    search_keys = ["_MAJOR", "_MINOR", "_PATCH", "_DEV"]

    if full:
        version = date.today().strftime("%y%m%d") + "_ahoy_"

    for line in lines:
        if "VERSION_" in line:
            for key in search_keys:
                idx = line.find(key)
                if idx != -1:
                    version += line[idx + 13:].strip() + "."

    version = version.rstrip(".")

    if full:
        version += f"_{get_git_sha()}"

    return version



# -----------------------------
# Library parsing
# -----------------------------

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



# -----------------------------
# HTML processing
# -----------------------------

def find_lang(file):
    with open('../lang.json') as j:
        lang_data = json.load(j)
        for l in lang_data["files"]:
            if l["name"] == file:
                return l
    return None



def translate(file, data, lang="de"):
    lang_json = find_lang(file)
    if lang_json:
        for token in re.findall(r'\{\#([A-Z0-9_]+)\}', data):
            for e in lang_json["list"]:
                if token == e["token"]:
                    data = data.replace(f"{{#{token}}}", e[lang])
    return data



def html_parts(file, header, nav, footer, version_path, build_flags, lib_deps, lang):
    with open(file) as f:
        lines = f.readlines()
    with open(header) as f:
        header_lines = f.readlines()
    with open(nav) as f:
        nav_lines = f.readlines()
    with open(footer) as f:
        footer_lines = f.readlines()

    processed_lines = []
    for line in lines:
        if "{#HTML_HEADER}" in line:
            processed_lines.extend(header_lines)
        elif "{#HTML_NAV}" in line:
            processed_lines.extend(nav_lines)
        elif "{#HTML_FOOTER}" in line:
            processed_lines.extend(footer_lines)
        else:
            processed_lines.append(line)

    lines_mod = prepro_conv(processed_lines, build_flags)
    content = "".join(lines_mod)
    version_str = read_version(version_path)
    git_link = f'<a target="_blank" href="https://github.com/lumapu/ahoy/commits/{get_git_sha()}">{get_git_sha()} :: {version_str}</a>'

    placeholders = {
        "{#VERSION}": version_str,
        "{#VERSION_FULL}": read_version(version_path, full=True),
        "{#VERSION_GIT}": git_link,
        "{#LIBS}": lib_deps_to_html(lib_deps)
    }
    for key, val in placeholders.items():
        content = content.replace(key, val)

    content = translate(file, content, lang)
    content = translate("general", content, lang)
    return content



# -----------------------------
# File conversion to header
# -----------------------------

def convert_to_header(in_file, version_path, build_flags, lib_deps, lang):
    file_type = in_file.split(".")[1]
    define = in_file.split(".")[0].upper()
    define2 = file_type.upper()
    in_file_var = in_file.replace(".", "_")

    out_dir = "html/h" if os.getcwd()[-4:] != "html" else "h"
    Path(out_dir).mkdir(exist_ok=True)
    out_file = f"{out_dir}/{in_file_var}.h"
    tmp_file = f"{out_dir}/tmp/{in_file}"

    # --- Read file content ---
    content = ""
    if file_type == "ico":
        with open(in_file, "rb") as f:
            content_bytes = f.read()
    else:
        if file_type in ("html", "js"):
            content = html_parts(in_file, "includes/header.html", "includes/nav.html",
                                 "includes/footer.html", version_path, build_flags, lib_deps, lang)
        else:
            with open(in_file) as f:
                content = f.read()

        if file_type == "css":
            content = re.sub(r"(\;|\}|\:|\{)\s+", r'\1', content.replace('\n', ''))
        content_bytes = content.encode('utf-8')

    sha256_hash = hashlib.sha256(content_bytes).hexdigest()

    # --- Check existing SHA to skip unchanged files ---
    read_sha = "abcdef"  # default to force conversion
    if os.path.exists(out_file):
        with open(out_file, "r") as f:
            old_content = f.read()
            match = re.search(r'_sha256 "\\"([a-fA-F0-9]{64})\\""', old_content)
            if match:
                read_sha = match.group(1)
        # Always convert about_html.h
        if out_file.endswith("about_html.h"):
            read_sha = "abcdef"

    if sha256_hash == read_sha:
        print(f"Skipping {out_file} (no change since last compilation)")
        return
    else:
        print(f"Updating {out_file}")
        if os.path.exists(out_file):
            os.remove(out_file)

    with open(tmp_file, "w") as f:
        f.write(content)

    # --- Write new header ---
    with open(out_file, "w") as f:
        f.write(f"#ifndef __{define}_{define2}_H__\n#define __{define}_{define2}_H__\n")
        zipped = gzip.compress(content_bytes)
        zipped_str = ", ".join(f"0x{b:02x}" for b in zipped)
        f.write(f"#define {in_file_var}_len {len(zipped)}\n")
        f.write(f"#define {in_file_var}_sha256 \"\\\"{sha256_hash}\\\"\"\n")
        f.write(f"const uint8_t {in_file_var}[] PROGMEM = {{\n{zipped_str}}};\n")
        f.write(f"#endif /*__{define}_{define2}_H__*/\n")



# -----------------------------
# Main
# -----------------------------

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
        convert_to_header(f, "../../version.h", build_flags, lib_deps, lang)



print(f"\n=== convertHtml.py ===")
main()
