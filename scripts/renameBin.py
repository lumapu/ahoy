import os
from datetime import date
import json
import subprocess
import shutil
Import("env")

def readVersion(defines):
    with open(defines, "r") as f:
        lines = f.readlines()

    today = date.today()
    values = {}

    for line in lines:
        parts = line.strip().split()
        if len(parts) >= 3 and parts[0] == "#define":
            if parts[1] in ("VERSION_MAJOR", "VERSION_MINOR", "VERSION_PATCH", "VERSION_DEV"):
                values[parts[1]] = parts[2]

    required = ("VERSION_MAJOR", "VERSION_MINOR", "VERSION_PATCH", "VERSION_DEV")
    missing = [key for key in required if key not in values]
    if missing:
        raise RuntimeError("missing version defines: " + ", ".join(missing))

    versionnumber = ".".join(values[key] for key in required)
    version = today.strftime("%y%m%d") + "_ahoy_" + versionnumber

    return [versionnumber, version]

def get_git_sha():
    try:
        return subprocess.check_output(['git', 'rev-parse', '--short', 'HEAD']).decode('ascii').strip()[:7]
    except:
        return "0000000"

def rename(defines):
    version = readVersion(defines)
    sha = get_git_sha()
#    newName = ".pio/build/" + env['PIOENV'] + "/" + version[1] + "_" + sha + "_" + env['PIOENV']
    newName = ".pio/" + version[1] + "_" + sha + "_" + env['PIOENV']

    try:
        os.remove(newName + ".bin")
    except OSError:
        pass
    shutil.copy(".pio/build/" + env['PIOENV'] + "/firmware.bin", newName + ".bin")
    #os.rename(".pio/build/" + env['PIOENV'] + "/firmware.bin", newName + ".bin")

    try:
        os.remove(newName + ".elf")
    except OSError:
        pass
    shutil.copy(".pio/build/" + env['PIOENV'] + "/firmware.elf", newName + ".elf")
    #os.rename(".pio/build/" + env['PIOENV'] + "/firmware.elf", newName + ".elf")



def main(target, source, env):
    if env["PIOENV"].endswith("_factory"):
        return
    rename("version.h")

# ensure that script is called once firmeware was compiled
env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", main)
