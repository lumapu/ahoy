Import("env")
import atexit
import os
import subprocess

PATCHES = ["history.patch"]
project_dir = env.subst("$PROJECT_DIR")
applied = []

def git_apply(patch_file, *args):
    return subprocess.run(["git", "apply", *args, patch_file],
                          cwd=project_dir, capture_output=True, text=True)

# Revert at process exit: runs after every build of this env, also when the
# build was up to date, failed or was aborted. Only reverts what was applied here.
def revert_patches():
    while applied:
        patch_file = applied.pop()
        name = os.path.basename(patch_file)
        res = git_apply(patch_file, "--reverse")
        if res.returncode == 0:
            print(f"[PATCH] Reverted: {name}")
        else:
            print(f"[PATCH] Failed (revert) {name}:\n{res.stderr}")

atexit.register(revert_patches)

for name in PATCHES:
    patch_file = os.path.join(project_dir, "../patches", name)
    if not os.path.exists(patch_file):
        print(f"[PATCH] File not found: {patch_file}")
        env.Exit(1)
    if git_apply(patch_file, "--check", "--reverse").returncode == 0:
        print(f"[PATCH] Already present, left untouched: {name}")
        continue
    res = git_apply(patch_file)
    if res.returncode != 0:
        print(f"[PATCH] Failed (apply) {name}:\n{res.stderr}")
        env.Exit(1)
    applied.append(patch_file)
    print(f"[PATCH] Applied: {name}")
