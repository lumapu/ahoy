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
import hashlib
import base64
Import("env")
build_flags = []

import htmlPreprocessorDefines as prepro
import gitInfo
from html import escape

git_info = gitInfo.getGitInfo() # once, before chdir to web/html

def getFlagsOfEnv(env):
    config = configparser.ConfigParser()
    config.read('platformio.ini')
    global build_flags
    flags = config[env]['build_flags'].split('\n')

    for i in range(len(flags)):
        if flags[i][:2] == "-D" or flags[i][:2] == "${":
            flags[i] = flags[i][2:]
        if flags[i][-13:-1] == ".build_flags":
            getFlagsOfEnv(flags[i].split(".build_flags")[0])
        elif len(flags[i]) > 0:
            build_flags = build_flags + [flags[i]]

def parseDefinesH():
    global build_flags
    pattern = r'^\s*#\s*define\s+(\w+)'

    with open("defines.h", "r") as f:
        for line in f:
            match = re.match(pattern, line)
            if match:
                build_flags += [match.group(1)]

    # optional modules which can be enabled by an (uncommented) #define
    # in config/config.h or config/config_override.h
    optional = ["ENABLE_SUNSPEC"]
    for path in ["config/config.h", "config/config_override.h"]:
        if not os.path.isfile(path):
            continue
        with open(path, "r") as f:
            for line in f:
                match = re.match(pattern, line)
                if match and match.group(1) in optional and match.group(1) not in build_flags:
                    build_flags += [match.group(1)]


def get_build_flags():
    getFlagsOfEnv("env:" + env['PIOENV'])
    config = configparser.ConfigParser()
    config.read('platformio.ini')
    parseDefinesH()

    # translate board
    board = config["env:" + env['PIOENV']]['board']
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
        return subprocess.check_output(['git', 'rev-parse', '--short', 'HEAD']).decode('ascii').strip()
    except:
        return "0000000"

def readVersion(path):
    f = open(path, "r")
    lines = f.readlines()
    f.close()

    today = date.today()
    search = ["_MAJOR", "_MINOR", "_PATCH"]
    ver = ""
    for line in lines:
        if(line.find("VERSION_") != -1):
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
    search = ["_MAJOR", "_MINOR", "_PATCH"]
    version = today.strftime("%y%m%d") + "_ahoy_"
    for line in lines:
        if(line.find("VERSION_") != -1):
            for s in search:
                p = line.find(s)
                if(p != -1):
                    version += line[p+13:].rstrip() + "."
    version = version[:-1] + "_" + get_git_sha()
    return version

# cache key of css/js files (?v=), they are cached 7 days by the browser.
# Content based, so it changes with every change of these files, also
# between builds with the same firmware version.
def assetVersion():
    h = hashlib.md5()
    for name in ("api.js", "style.css", "colorBright.css", "colorDark.css"):
        with open(name, "rb") as f:
            h.update(f.read())
    return h.hexdigest()[:8]

def minifyCss(data):
    data = data.replace('\n', '')
    return re.sub(r"(\;|\}|\:|\{)\s+", r'\1', data) # whitespaces inner css

# INLINE_WEB_ASSETS: style.css, api.js and the favicon are copied into each
# page, a page load needs only one connection to the ESP (low memory).
# colors.css stays a separate (small, cached) request: it depends on the
# dark mode setting.
def inlineAssets(p):
    def read(name, mode="r"):
        with open(name, mode) as f:
            return f.read()
    p, n1 = re.subn(r'<script type="text/javascript" src="api\.js\?v=[0-9a-f]+"></script>',
        lambda m: '<script type="text/javascript">\n' + read("api.js") + '\n</script>', p)
    p, n2 = re.subn(r'<link rel="stylesheet" type="text/css" href="style\.css\?v=[0-9a-f]+"/>',
        lambda m: '<style>' + minifyCss(read("style.css")) + '</style>', p)
    p, n3 = re.subn(r'<link rel="icon" type="image/x-icon" href="/favicon\.ico">',
        lambda m: '<link rel="icon" type="image/x-icon" href="data:image/x-icon;base64,' + base64.b64encode(read("favicon.ico", "rb")).decode() + '">', p)
    if (n1, n2, n3) != (1, 1, 1):
        print("ERROR: inlineAssets: header tags not found " + str((n1, n2, n3)))
        exit(1)
    return p

def htmlParts(file, header, nav, footer, versionPath, lang):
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
    version = readVersion(versionPath);
    # build info: fork/repository, branch/tag, commit and build time
    gi = git_info
    buildInfo = " &middot; ".join(escape(x) for x in [version, gi["repo"], gitInfo.refText(gi), gi["sha"], gi["build_time"]] if x != "")
    if gi["commit_url"] != "":
        link = '<a target="_blank" href="' + escape(gi["commit_url"]) + '">' + buildInfo + '</a>'
    else:
        link = buildInfo
    p = ""
    for line in linesMod:
        p += line

    p = p.replace("{#ASSET_VERSION}", assetVersion())
    p = p.replace("{#VERSION}", version)
    p = p.replace("{#VERSION_FULL}", readVersionFull(versionPath))
    p = p.replace("{#VERSION_GIT}", link)
    p = p.replace("{#BUILD_INFO}", buildInfo)
    # footer: link to the repository, for forks also to the parent project
    upstreamLnk = '<li><a href="https://github.com/' + gitInfo.UPSTREAM + '" target="_blank">'
    if gi["upstream"] or gi["url"] == "":
        gitLinks = upstreamLnk + 'Github</a></li>'
    else:
        # one line: the footer has no space for another one
        gitLinks = '<li><a href="' + escape(gi["url"]) + '" target="_blank">Github ' + escape(gi["repo"]) + '</a>'
        gitLinks += ' (<a href="https://github.com/' + gitInfo.UPSTREAM + '" target="_blank">Upstream ' + gitInfo.UPSTREAM + '</a>)</li>'
    p = p.replace("{#GIT_LINKS}", gitLinks)
    p = p.replace("{#GIT_UPSTREAM}", "true" if gi["upstream"] else "false")

    p = translate(file, p, lang)
    p = translate("general", p, lang) # menu / header / footer

    if "INLINE_WEB_ASSETS" in build_flags: # all pages use includes/header.html
        p = inlineAssets(p)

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
                    #print("replace " + "{#" + x + "}" + " with " + e[lang])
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
        if fileType == "html":
            data = htmlParts(inFile, "includes/header.html", "includes/nav.html", "includes/footer.html", versionPath, lang)
        else:
            f = open(inFile, "r")
            data = f.read()
            f.close()

    if fileType == "css":
        data = minifyCss(data)

    length = len(data)

    f = open(outName, "w")
    f.write("#ifndef __{}_{}_H__\n".format(define, define2))
    f.write("#define __{}_{}_H__\n".format(define, define2))

    # mtime=0: without it the gzip header contains the current time, the
    # generated headers would differ on every build and force a recompile
    if fileType == "ico":
        zipped = gzip.compress(bytes(data), mtime=0)
    else:
        zipped = gzip.compress(bytes(data, 'utf-8'), mtime=0)
    zippedStr = ""
    for i in range(len(zipped)):
        zippedStr += "0x{:02x}".format(zipped[i]) #hex(zipped[i])
        if (i + 1) != len(zipped):
            zippedStr += ", "
        if (i + 1) % 16 == 0 and i != 0:
            zippedStr += "\n"
    f.write("#define {}_len {}\n".format(inFileVarName, len(zipped)))
    f.write("const uint8_t {}[] PROGMEM = {{\n{}}};\n".format(inFileVarName, zippedStr))
    f.write("#endif /*__{}_{}_H__*/\n".format(define, define2))
    f.close()


# build info for the firmware (REST API), same values as in the web pages
def writeBuildInfo(path):
    def cstr(v):
        return '"' + v.replace("\\", "\\\\").replace('"', '\\"') + '"'
    gi = git_info
    with open(path, "w") as f:
        f.write("#ifndef __BUILDINFO_H__\n#define __BUILDINFO_H__\n")
        f.write("#define AUTO_GIT_REPO "     + cstr(gi["repo"]) + "\n")
        f.write("#define AUTO_GIT_REPO_URL " + cstr(gi["url"]) + "\n")
        f.write("#define AUTO_GIT_BRANCH "   + cstr(gi["branch"]) + "\n")
        f.write("#define AUTO_GIT_TAG "      + cstr(gi["tag"]) + "\n")
        f.write("#define AUTO_GIT_UPSTREAM " + ("true" if gi["upstream"] else "false") + "\n")
        # short form for displays: '*' marks uncommitted changes
        f.write("#define AUTO_GIT_SHA_SHORT " + cstr(gi["sha_plain"] + ("*" if gi["sha"] != gi["sha_plain"] else "")) + "\n")
        f.write("#define AUTO_BUILD_TIME "   + cstr(gi["build_time"]) + "\n")
        f.write("#endif /*__BUILDINFO_H__*/\n")

def main():
    get_build_flags()

    # delete all files in the 'h' dir
    wd = 'web/html/h'

    if os.path.exists(wd):
        for f in os.listdir(wd):
            os.remove(os.path.join(wd, f))
    wd += "/tmp"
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

    # get language from environment
    lang = "en"
    if env['PIOENV'][-3:] == "-de":
        lang = "de"


    writeBuildInfo("h/buildinfo.h")

    # go throw the array
    for val in files_grabbed:
        convert2Header(val, "../../defines.h", lang)


main()
