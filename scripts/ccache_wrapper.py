# Optional ccache for PlatformIO/SCons, including framework and libraries.
# Keep TEMPFILE expansion intact and NEVER wrap linker commands.
import shutil

Import("env")

ccache = shutil.which("ccache")
if not ccache:
    print("[ccache] not found; normal compilation")
else:
    try:
        Import("projenv")
    except Exception:
        projenv = None

    # TEMPFILE must run first: it returns "compiler @response-file" on
    # Windows. Prefixing CC/CXX instead would incorrectly put ccache inside
    # TEMPFILE, causing ccache to receive only @response-file as its program.
    # Apply the prefix to both PIO construction environments, as framework and
    # project objects need not use the same environment.
    prefix = '"{}" '.format(ccache.replace('\\', '/'))
    count = 0
    for label, build_env in (("env", env), ("projenv", projenv)):
        if build_env is None:
            continue
        changed = []
        for var in ("CCCOM", "CXXCOM", "SHCCCOM", "SHCXXCOM"):
            command = build_env.get(var)
            if not command:
                continue
            command = str(command)
            if "ccache" in command.lower():
                continue
            # Important: prefix OUTSIDE ${TEMPFILE(...)} expansion.
            # LINK/LINKCOM and CC/CXX are deliberately untouched.
            build_env.Replace(**{var: prefix + command})
            changed.append(var)
            count += 1
        print("[ccache] {} patched: {}".format(label, ", ".join(changed) or "none"))
    print("[ccache] executable: {}".format(ccache))
    if not count:
        print("[ccache] WARNING: no compile commands patched")
