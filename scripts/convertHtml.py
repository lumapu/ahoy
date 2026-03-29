Import("env")

import re
import os
import gzip
import glob
import json
import hashlib
import subprocess
from datetime import date
from pathlib import Path
import configparser
from htmlPreprocessorDefines import conv as prepro_conv



# --------------------------------------------------
# PlatformIO config loader
# --------------------------------------------------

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



# --------------------------------------------------
# DEFINES (robust gegen PlatformIO timing issues)
# --------------------------------------------------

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



# --------------------------------------------------
# Resolve extends chains (INI fallback)
# --------------------------------------------------

def resolve_ini_option(config, section, key, seen=None):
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
                parts.append(resolve_ini_option(config, p, key, seen.copy()))

    if value:
        parts.append(value)

    return "\n".join(parts)



# --------------------------------------------------
# Collect build flags + libs
# --------------------------------------------------

def get_build_flags_and_libs():
    config = load_platformio_config()
    env_section = f"env:{env['PIOENV']}"

    defines = collect_defines()

    # Fallback wenn PlatformIO noch nicht fertig ist
    # if len(defines) < 10:
    #     print("Fallback: parsing build_flags from INI")
    #     raw = resolve_ini_option(config, env_section, "build_flags")
    #     for line in raw.splitlines():
    #         line = line.strip()
    #         if line.startswith("-D"):
    #             flag = line[2:]
    #             defines.add(flag)
    #             defines.add(flag.split("=")[0])

    build_flags = list(defines)

    # board detection
    try:
        board = env.subst("$BOARD")
    except:
        board = ""

    try:
        platform = env.subst("$PIOPLATFORM")
    except:
        platform = ""

    if "esp32" in platform.lower():
        build_flags.append("ESP32")

    if "s3" in board.lower():
        build_flags.append("ESP32-S3")

    # libs
    raw_libs = resolve_ini_option(config, env_section, "lib_deps")
    lib_deps = [
        l.strip()
        for l in raw_libs.splitlines()
        if l.strip() and not l.startswith(("#", ";"))
    ]

    print("\nDetected environment:")
    print("    ENV:", env["PIOENV"])

    print("\nDetected defines:")
    for d in sorted(build_flags):
        print("   ", d)

    return build_flags, lib_deps



# --------------------------------------------------
# Git / Version
# --------------------------------------------------

def get_git_sha():
    try:
        return subprocess.check_output(
            ["git", "rev-parse", "--short", "HEAD"]
        ).decode().strip()
    except:
        return "0000000"


def read_version(path, full=False):
    with open(path) as f:
        lines = f.readlines()

    version = ""
    keys = ["_MAJOR", "_MINOR", "_PATCH", "_DEV"]

    if full:
        version = date.today().strftime("%y%m%d") + "_ahoy_"

    for line in lines:
        if "VERSION_" in line:
            for k in keys:
                idx = line.find(k)
                if idx != -1:
                    version += line[idx + 13:].strip() + "."

    version = version.rstrip(".")

    if full:
        version += "_" + get_git_sha()

    return version



# --------------------------------------------------
# HTML helpers
# --------------------------------------------------

def lib_deps_to_html(lib_deps):
    html = []
    for dep in lib_deps:
        html.append(f"<span>{dep}</span><span></span><span></span>")
    return "\n".join(html)


def html_parts(file, version_path, build_flags, lib_deps):
    try:
        with open(file, encoding="utf-8") as f:
            content = f.read()
    except UnicodeDecodeError:
        with open(file, encoding="latin-1") as f:
            content = f.read()

    content = "".join(prepro_conv(content.splitlines(True), build_flags))

    version = read_version(version_path)
    content = content.replace("{#VERSION}", version)
    content = content.replace("{#LIBS}", lib_deps_to_html(lib_deps))

    return content



# --------------------------------------------------
# Convert HTML → header
# --------------------------------------------------

def convert_to_header(file, version_path, build_flags, lib_deps):
    name = file.replace(".", "_")
    out_dir = "h"
    Path(out_dir).mkdir(exist_ok=True)

    out_file = f"{out_dir}/{name}.h"

    content = html_parts(file, version_path, build_flags, lib_deps)
    data = gzip.compress(content.encode())

    sha = hashlib.sha256(data).hexdigest()

    if os.path.exists(out_file):
        with open(out_file) as f:
            if sha in f.read():
                print("skip", out_file)
                return

    print("build", out_file)

    with open(out_file, "w") as f:
        f.write(f"#define {name}_len {len(data)}\n")
        f.write(f"#define {name}_sha256 \"{sha}\"\n")
        f.write(
            "const uint8_t "
            + name
            + "[] PROGMEM = {"
            + ",".join(f"0x{b:02x}" for b in data)
            + "};"
        )



# --------------------------------------------------
# MAIN
# --------------------------------------------------

def main():
    build_flags, lib_deps = get_build_flags_and_libs()

    os.chdir("web/html")

    files = []
    for ext in ("*.html", "*.css", "*.js", "*.json", "*.ico"):
        files += glob.glob(ext)

    for f in files:
        convert_to_header(f, "../../version.h", build_flags, lib_deps)



print(f"\n=== convertHtml.py ===")
main()