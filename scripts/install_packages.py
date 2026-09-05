import sys
import subprocess
from SCons.Script import Import

Import("env")

REQUIRED_PACKAGES = ["pyyaml"]

def install_missing_packages():
    for package in REQUIRED_PACKAGES:
        try:
            __import__(package)
        except ImportError:
            print(f"[PlatformIO-Script] install missing package: {package}...")

            env.Execute(f'"$PYTHONEXE" -m pip install {package}')

install_missing_packages()
