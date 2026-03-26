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

def resolve_value(config, section, key, seen=None):
    if seen is None:
        seen = set()

    val = config.get(section, key, fallback="")

    # literal ${env.KEY}
    if val.strip() == "${env." + key + "}":
        if config.has_option("env", key):
            return config.get("env", key)
        return ""

    pattern = re.compile(r"\$\{env:([^}]+)\}")

    while True:
        match = pattern.search(val)
        if not match:
            break

        ref_key = match.group(1)
        if '.' not in ref_key:
            break

        ref_env, ref_param = ref_key.split('.', 1)
        ref_section = f"env:{ref_env}"

        if ref_section in seen:
            print(f"Circular reference detected in {ref_section}")
            break

        seen.add(ref_section)

        if config.has_option(ref_section, ref_param):
            replacement = resolve_value(config, ref_section, ref_param, seen)
        else:
            replacement = ""

        val = val[:match.start()] + replacement + val[match.end():]

    return val


def get_build_flags_and_libs():
    """Reads build flags and library dependencies from platformio.ini."""
    config = configparser.ConfigParser()
    config.read('platformio.ini')

    env_section = f"env:{env['PIOENV']}"
    build_flags = []
    lib_deps = []

    # --- Build flags ---
    def _resolve_flags(flag_list):
        for f in flag_list:
            f = f.strip()
            if not f:
                continue

            # Strip "-D" prefix so we only keep the define token/value
            if f.startswith("-D"):
                f = f[2:].strip()

            # PlatformIO-style include: ${section.key}
            if f.startswith("${") and f.endswith("}"):
                inner = f[2:-1].strip()  # e.g. "ze-defines.build_flags"
                if "." in inner:
                    sec, key = inner.split(".", 1)

                    # Common case: include another section's build_flags
                    if key == "build_flags":
                        included = resolve_value(config, sec, "build_flags")
                        _resolve_flags(included.splitlines())
                        continue

            # Some projects use bare "section.build_flags" (without ${...})
            if f.endswith(".build_flags"):
                sec = f[:-len(".build_flags")]
                included = resolve_value(config, sec, "build_flags")
                _resolve_flags(included.splitlines())
                continue

            build_flags.append(f)

    raw_flags = resolve_value(config, env_section, "build_flags")
    _resolve_flags(raw_flags.split('\n'))

    # Add board-specific flags
    board = resolve_value(config, env_section, 'board')
    board_flags = {
        "esp12e": ["ESP8266"],
        "esp8285": ["ESP8266"],
        "lolin_d32": ["ESP32"],
        "lolin_s2_mini": ["ESP32", "ESP32-S2"],
        "lolin_c3_mini": ["ESP32", "ESP32-C3"],
        "esp32-s3-devkitc-1": ["ESP32", "ESP32-S3"]
    }
    build_flags.extend(board_flags.get(board, []))

    # --- Library dependencies ---
    raw_libs = resolve_value(config, env_section, "lib_deps")
    lib_deps = [l.strip() for l in raw_libs.split('\n') if l.strip()]

    return build_flags, lib_deps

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

    search_keys = ["_MAJOR", "_MINOR", "_PATCH", "_DEV"]
    if full:
        version = date.today().strftime("%y%m%d") + "_ahoy_"
    else:
        version = ""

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
    else:
        lang = "en"

    # Process files
    os.chdir('./web/html')
    file_types = ('*.html', '*.css', '*.js', '*.ico', '*.json')
    files = [f for pattern in file_types for f in glob.glob(pattern)]

    for f in files:
        convert_to_header(f, "../../version.h", build_flags, lib_deps, lang)

main()
