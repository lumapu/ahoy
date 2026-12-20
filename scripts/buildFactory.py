import os
import subprocess
import json
from pathlib import Path
from datetime import date
import shutil
from SCons.Script import DefaultEnvironment
from add_littlefs_binary import buildFactory

env = DefaultEnvironment() 

def copyFactoryArtifact(env):
    values = {}
    with open("version.h", "r") as f:
        for line in f:
            parts = line.strip().split()
            if len(parts) >= 3 and parts[0] == "#define":
                if parts[1] in ("VERSION_MAJOR", "VERSION_MINOR", "VERSION_PATCH", "VERSION_DEV"):
                    values[parts[1]] = parts[2]

    required = ("VERSION_MAJOR", "VERSION_MINOR", "VERSION_PATCH", "VERSION_DEV")
    missing = [key for key in required if key not in values]
    if missing:
        raise RuntimeError("missing version defines: " + ", ".join(missing))

    try:
        sha = subprocess.check_output(["git", "rev-parse", "--short", "HEAD"]).decode("ascii").strip()[:7]
    except Exception:
        sha = "0000000"

    version = ".".join(values[key] for key in required[:3])
    if int(values["VERSION_DEV"]) > 0:
        version += "." + values["VERSION_DEV"]
    name = date.today().strftime("%y%m%d") + "_ahoy_" + version + "_" + sha + "_" + env["PIOENV"] + ".bin"
    source = Path(".pio/build") / env["PIOENV"] / "firmware.factory.bin"
    target = Path(".pio") / name

    if not source.is_file():
        raise RuntimeError("factory binary not found: " + str(source))

    shutil.copy(source, target)
    print("Factory binary copied to " + str(target))


def main(target, source, env):
    file_path = Path("data/settings.json")
    created_file = False

    if not file_path.exists():
        file_path.parent.mkdir(parents=True, exist_ok=True)
        file_path.write_text("{}")
        created_file = True

    try:
        buildFactory(env)
        copyFactoryArtifact(env)
        
    finally:
        if created_file:
            if file_path.exists():
                file_path.unlink()
            
            try:
                file_path.parent.rmdir()
            except OSError:
                pass

# ensure that script is called once firmware was compiled
env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", main)
