Import("env")
import os
import subprocess

PATCHES = ["history.patch"]

def run_git_apply(patch_name, reverse=False):
    project_dir = env.subst("$PROJECT_DIR")
    patch_file = os.path.join(project_dir, "../patches", patch_name)

    if not os.path.exists(patch_file):
        print(f"[PATCH] File not found: {patch_file}")
        env.Exit(1)

    # Check if already in target state (applied if reverse=False, reverted if reverse=True)
    check_args = ["git", "apply", "--check", patch_file]
    if not reverse:
        check_args.insert(2, "--reverse")

    if subprocess.run(check_args, cwd=project_dir, capture_output=True).returncode == 0:
        return

    # Apply or revert
    apply_args = ["git", "apply", patch_file]
    if reverse:
        apply_args.insert(2, "--reverse")

    res = subprocess.run(apply_args, cwd=project_dir, capture_output=True, text=True)
    if res.returncode == 0:
        action = "Reverted" if reverse else "Applied"
        print(f"[PATCH] {action}: {patch_name}")
    else:
        print(f"[PATCH] Failed ({'revert' if reverse else 'apply'}) {patch_name}:\n{res.stderr}")
        env.Exit(1)

# 1. Apply immediately (runs in pre-phase)
for p in PATCHES:
    run_git_apply(p, reverse=False)

# 2. Revert automatically after build finishes
def revert_patches(source, target, env):
    for p in reversed(PATCHES):
        run_git_apply(p, reverse=True)

env.AddPostAction("buildprog", revert_patches)
