import re
import os
import gzip
import glob
import shutil
import json
from datetime import date
from pathlib import Path
import subprocess
import configparser
import sys
import hashlib
Import("env")
build_flags = []
lib_deps = []
versionStr = "0.0.0.0"

import htmlPreprocessorDefines as prepro

def resolve_value(config, section, key, seen=None):
    if seen is None:
        seen = set()

    val = config.get(section, key, fallback="")

    #if key != "build_flags":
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
            val = val[:match.start()] + replacement + val[match.end():]
        else:
            val = val[:match.start()] + "" + val[match.end():]

    return val


def getFlagsOfEnv(env):
    config = configparser.ConfigParser()
    config.read('platformio.ini')
    global build_flags
    flags_raw = resolve_value(config, env, 'build_flags')
    flags = flags_raw.split('\n')

    for i in range(len(flags)):
        if flags[i][:2] == "-D" or flags[i][:2] == "${":
            flags[i] = flags[i][2:].strip()
        if flags[i][-13:-1] == ".build_flags":
            getFlagsOfEnv(flags[i].split(".build_flags")[0])
        elif len(flags[i]) > 0:
            build_flags = build_flags + [flags[i]]

    #print(build_flags)

def getLibDepsOfEnv(env):
    global lib_deps
    config = configparser.ConfigParser()
    config.read('platformio.ini')

    raw = resolve_value(config, env, "lib_deps")
    #print(f"raw {raw}")
    lib_deps = [l.strip() for l in raw.split("\n") if l.strip()]


def get_build_flags():
    getFlagsOfEnv("env:" + env['PIOENV'])
    getLibDepsOfEnv("env:" + env['PIOENV'])
    config = configparser.ConfigParser()
    config.read('platformio.ini')

    # translate board
    board = resolve_value(config, "env:" + env['PIOENV'], 'board')
    if board == "esp12e" or board == "esp8285":
        build_flags.append("ESP8266")
    elif board == "lolin_d32":
        build_flags.append("ESP32")
    elif board == "lolin_s2_mini":
        build_flags.append("ESP32")
        build_flags.append("ESP32-S2")
    elif board == "lolin_c3_mini":
        build_flags.append("ESP32")
        build_flags.append("ESP32-C3")
    elif board == "esp32-s3-devkitc-1":
        build_flags.append("ESP32")
        build_flags.append("ESP32-S3")

def get_git_sha():
    try:
        return subprocess.check_output(['git', 'rev-parse', '--short', 'HEAD']).decode('ascii').strip()[:7]
    except:
        return "0000000"

def readVersion(path):
    f = open(path, "r")
    lines = f.readlines()
    f.close()

    today = date.today()
    search = ["_MAJOR", "_MINOR", "_PATCH", "_DEV"]
    ver = ""
    for line in lines:
        if(line.find("#define VERSION_") != -1):
            for s in search:
                p = line.find(s)
                if(p != -1):
                    ver += line[p+13:].rstrip() + "."
    return ver[:-1]

def readVersionFull(path):
    f = open(path, "r")
    lines = f.readlines()
    f.close()

    today = date.today()
    search = ["_MAJOR", "_MINOR", "_PATCH", "_DEV"]
    version = today.strftime("%y%m%d") + "_ahoy_"
    for line in lines:
        if(line.find("VERSION_") != -1):
            for s in search:
                p = line.find(s)
                if(p != -1):
                    version += line[p+13:].rstrip() + "."
    version = version[:-1] + "_" + get_git_sha()
    return version

def parse_lib_dep(dep: str):
    dep = dep.strip()

    name = ""
    link = ""
    version = ""

    # URL with version using @ or #
    if dep.startswith("http"):
        if "@" in dep:
            link, version = dep.split("@", 1)
        elif "#" in dep:
            link, version = dep.split("#", 1)
        else:
            link = dep

        link = link.strip()
        version = version.strip()

        name = link.rstrip("/").split("/")[-1]
        name = name.replace(".git", "")

    # Registry style: author/name @ version
    elif "@" in dep:
        left, version = dep.split("@", 1)
        name = left.split("/")[-1].strip()
        link = left.strip()
        version = version.strip()

    # Plain name only
    else:
        name = dep

    version = version.lstrip("v^")

    return name, link, version

def lib_deps_to_html(lib_deps):
    html = []

    for dep in lib_deps:
        name, link, version = parse_lib_dep(dep)

        html.append(f"<span>{name}</span>")

        if link:
            html.append(f'<span><a href="{link}" target="_blank" rel="noopener">{link}</a></span>')
        else:
            html.append("<span></span>")

        html.append(f"<span>{version}</span>")

    return "\n".join(html)


def htmlParts(file, header, nav, footer, versionPath, lang):
    global versionStr

    f = open(file, "r")
    lines = f.readlines()
    f.close();

    f = open(header, "r")
    h = f.readlines()
    f.close()

    f = open(nav, "r")
    n = f.readlines()
    f.close()

    f = open(footer, "r")
    fo = f.readlines()
    f.close()

    linesExt = []
    for line in lines:
        if line.find("{#HTML_HEADER}") != -1:
            linesExt.extend(h)
        elif line.find("{#HTML_NAV}") != -1:
            linesExt.extend(n)
        elif line.find("{#HTML_FOOTER}") != -1:
            linesExt.extend(fo)
        else:
            linesExt.append(line)

    linesMod = prepro.conv(linesExt, build_flags)

    #placeholders
    link = '<a target="_blank" href="https://github.com/lumapu/ahoy/commits/' + get_git_sha() + '">' + get_git_sha() + ' :: ' + versionStr + '</a>'
    p = ""
    for line in linesMod:
        p += line

    p = p.replace("{#VERSION}", versionStr)
    p = p.replace("{#VERSION_FULL}", readVersionFull(versionPath))
    p = p.replace("{#VERSION_GIT}", link)
    p = p.replace("{#LIBS}", lib_deps_to_html(lib_deps))

    p = translate(file, p, lang)
    p = translate("general", p, lang) # menu / header / footer

    f = open("tmp/" + file, "w")
    f.write(p);
    f.close();
    return p

def findLang(file):
    with open('../lang.json') as j:
        lang = json.load(j)

        for l in lang["files"]:
            if l["name"] == file:
                return l

    return None

def translate(file, data, lang="de"):
    json = findLang(file)

    if None != json:
        matches = re.findall(r'\{\#([A-Z0-9_]+)\}', data)
        for x in matches:
            for e in json["list"]:
                if x == e["token"]:
                    data = data.replace("{#" + x + "}", e[lang])
    return data


def convert2Header(inFile, versionPath, lang):
    fileType      = inFile.split(".")[1]
    define        = inFile.split(".")[0].upper()
    define2       = inFile.split(".")[1].upper()
    inFileVarName = inFile.replace(".", "_")

    if os.getcwd()[-4:] != "html":
        outName = "html/" + "h/" + inFileVarName + ".h"
        inFile  = "html/" + inFile
        Path("html/h").mkdir(exist_ok=True)
    else:
        outName = "h/" + inFileVarName + ".h"

    data = ""
    if fileType == "ico":
        f = open(inFile, "rb")
        data = f.read()
        f.close()
    else:
        if fileType == "html" or fileType == "js":
            data = htmlParts(inFile, "includes/header.html", "includes/nav.html", "includes/footer.html", versionPath, lang)
        else:
            f = open(inFile, "r")
            data = f.read()
            f.close()

    if fileType == "css":
        data = data.replace('\n', '')
        data = re.sub(r"(\;|\}|\:|\{)\s+", r'\1', data) # whitespaces inner css

    length = len(data)

    fraw = open(inFile, "rb")
    sha256 = hashlib.sha256(fraw.read())
    fraw.close()

    readSha = "abcdef"
    if os.path.exists(outName):
        with open(outName, 'r') as file:
            content = file.read()

        sha256_pattern = r'_sha256 "\\"([a-fA-F0-9]{64})\\""'
        match = re.search(sha256_pattern, content)

        if match:
            readSha = match.group(1)
            #print(f'found sha: {readSha}, new sha: {sha256.hexdigest()}')

        if outName == "h/about_html.h":
            readSha = "abcdef" # always convert

    if sha256.hexdigest() == readSha:
        print(f'skipping {outName} (no change since last compilation)')
        return
    else:
        print(f'updating {outName}')
        if os.path.exists(outName):
            os.remove(outName)

    f = open(outName, "w")
    f.write("#ifndef __{}_{}_H__\n".format(define, define2))
    f.write("#define __{}_{}_H__\n".format(define, define2))

    if fileType == "ico":
        zipped = gzip.compress(bytes(data))
    else:
        zipped = gzip.compress(bytes(data, 'utf-8'))
    zippedStr = ""
    for i in range(len(zipped)):
        zippedStr += "0x{:02x}".format(zipped[i]) #hex(zipped[i])
        if (i + 1) != len(zipped):
            zippedStr += ", "
        if (i + 1) % 16 == 0 and i != 0:
            zippedStr += "\n"


    #total_bytes += len(zipped)
    f.write("#define {}_len {}\n".format(inFileVarName, len(zipped)))
    f.write("#define {}_sha256 \"\\\"{}\\\"\"\n".format(inFileVarName, sha256.hexdigest()))
    f.write("const uint8_t {}[] PROGMEM = {{\n{}}};\n".format(inFileVarName, zippedStr))
    f.write("#endif /*__{}_{}_H__*/\n".format(define, define2))
    f.close()


def main():
    global versionStr

    get_build_flags()

    envStoreFileName = "web/html/h/env.txt"
    if os.path.exists(envStoreFileName):
        with open(envStoreFileName, 'r') as file:
            content = file.read()
        if content != env['PIOENV']:
            # delete all files in the 'h' dir
            wd = 'web/html/h'
            if os.path.exists(wd):
                for f in os.listdir(wd):
                    os.remove(os.path.join(wd, f))

    wd = "web/html/h/tmp"
    if os.path.exists(wd):
        for f in os.listdir(wd):
            os.remove(os.path.join(wd, f))

    # grab all files with following extensions
    os.chdir('./web/html')
    types = ('*.html', '*.css', '*.js', '*.ico', '*.json') # the tuple of file types
    files_grabbed = []
    for files in types:
        files_grabbed.extend(glob.glob(files))

    Path("h").mkdir(exist_ok=True)
    Path("tmp").mkdir(exist_ok=True) # created to check if webpages are valid with all replacements
    shutil.copyfile("style.css", "tmp/style.css")

    versionStr = readVersion("../../version.h")
    if os.path.exists("h/version.txt"):
        with open("h/version.txt", "r") as file:
            content = file.read()
        if content != versionStr:
            for f in os.listdir("h"):
                os.remove(os.path.join("h", f))

    with open("h/version.txt", 'w') as file:
        file.write(versionStr)
    with open("h/env.txt", 'w') as file:
        file.write(env['PIOENV'])

    # get language from environment
    lang = "en"
    if env['PIOENV'][-3:] == "-de":
        lang = "de"


    # go throw the array
    for val in files_grabbed:
        convert2Header(val, "../../version.h", lang)

main()
