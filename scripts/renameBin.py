import os
from datetime import date
import json
import subprocess
import shutil
Import("env")

def readVersion(defines):
    f = open(defines, "r")
    lines = f.readlines()
    f.close()

    today = date.today()
    search = ["_MAJOR", "_MINOR", "_PATCH", "_DEV"]
    version = today.strftime("%y%m%d") + "_ahoy_"
    versionnumber = ""# "ahoy_v"
    for line in lines:
        if(line.find("#define VERSION_") != -1):
            for s in search:
                p = line.find(s)
                if(p != -1):
                    version += line[p+13:].rstrip() + "."
                    versionnumber += line[p+13:].rstrip() + "."

    return [versionnumber[:-1], version[:-1]]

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
    rename("version.h")

# ensure that script is called once firmeware was compiled
env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", main)
