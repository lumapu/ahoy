# Optional ccache integration for PlatformIO / SCons
# If ccache is not installed or not available in PATH, the build continues normally.

import shutil

Import("env")  # PlatformIO / SCons

ccache = shutil.which("ccache")

if not ccache:
    print("[ccache] not found - normal build without ccache")
else:
    patched = []

    for var in ("CCCOM", "CXXCOM", "SHCCCOM", "SHCXXCOM"):
        cmd = env.get(var, "")
        if cmd and "ccache" not in cmd:
            env[var] = f'"{ccache}" {cmd}'
            patched.append(var)

    print(f"[ccache] enabled: {ccache}")

    if patched:
        print(f"[ccache] patched: {', '.join(patched)}")
    else:
        print("[ccache] warning: no compiler commands patched")
