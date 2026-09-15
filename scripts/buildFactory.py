import os
import subprocess
import json
from pathlib import Path
import shutil
from SCons.Script import DefaultEnvironment
from add_littlefs_binary import buildFactory

env = DefaultEnvironment() 

def main(target, source, env):
    file_path = Path("data/settings.json")
    created_file = False

    if not file_path.exists():
        file_path.parent.mkdir(parents=True, exist_ok=True)
        file_path.write_text("{}")
        created_file = True
        print(f"[BuildFactory] {file_path} wurde temporär angelegt.")

    try:
        buildFactory(env)
        
    finally:
        if created_file:
            if file_path.exists():
                file_path.unlink()
                print(f"[BuildFactory] {file_path} wurde wieder gelöscht.")
            
            try:
                file_path.parent.rmdir()
            except OSError:
                pass

# ensure that script is called once firmware was compiled
env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", main)
