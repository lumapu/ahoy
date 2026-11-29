# build information of the git checkout the firmware is built from:
# repository (fork), branch, tag, commit hash and build time.
# Used by convertHtml.py (web pages) and auto_firmware_version.py (firmware).

import os
import re
import subprocess
from datetime import datetime

UPSTREAM = "lumapu/ahoy"

def _git(*args):
    try:
        out = subprocess.check_output(["git"] + list(args), stderr=subprocess.DEVNULL)
        return out.decode("utf-8").strip()
    except Exception:
        return ""

def _parseRemote(url):
    # git@github.com:owner/repo.git, ssh://git@host/owner/repo.git,
    # https://host/owner/repo(.git)
    m = re.match(r"^(?:[\w+.-]+://)?(?:[^@/]+@)?([^/:]+)(?::\d+)?[:/](.+?)(?:\.git)?/?$", url)
    if m is None:
        return "", ""
    return m.group(1), m.group(2)

def _remoteUrl():
    # 'origin' is the repository the checkout comes from (in a fork the
    # fork, even if the branch tracks an 'upstream' remote), otherwise the
    # remote of the tracked branch
    url = _git("remote", "get-url", "origin")
    if url == "":
        upstream = _git("rev-parse", "--abbrev-ref", "--symbolic-full-name", "@{u}")
        if "/" in upstream:
            url = _git("remote", "get-url", upstream.split("/")[0])
    return url

def getGitInfo():
    info = {}

    # GitHub Actions: checkout is often detached / without remote
    gh_repo = os.environ.get("GITHUB_REPOSITORY", "")
    if gh_repo != "":
        host, slug = os.environ.get("GITHUB_SERVER_URL", "https://github.com").split("://")[-1], gh_repo
    else:
        host, slug = _parseRemote(_remoteUrl())
    info["repo"] = slug if slug != "" else "unknown"
    info["url"] = ("https://" + host + "/" + slug) if slug != "" else ""
    info["upstream"] = (slug.lower() == UPSTREAM) and (host == "github.com")

    branch = _git("rev-parse", "--abbrev-ref", "HEAD")
    if branch in ("", "HEAD"):  # detached HEAD
        branch = os.environ.get("GITHUB_HEAD_REF", "") or os.environ.get("GITHUB_REF_NAME", "")
    info["branch"] = branch

    info["tag"] = _git("describe", "--tags", "--exact-match", "HEAD")

    sha = _git("rev-parse", "--short=8", "HEAD")
    info["sha_plain"] = sha if sha != "" else "00000000"
    # tracked files modified (untracked files are ignored)
    dirty = _git("status", "--porcelain", "--untracked-files=no") != ""
    info["sha"] = info["sha_plain"] + ("-dirty" if dirty else "")

    # reproducible builds may set SOURCE_DATE_EPOCH
    epoch = os.environ.get("SOURCE_DATE_EPOCH", "")
    ts = datetime.fromtimestamp(int(epoch)) if epoch.isdigit() else datetime.now()
    info["build_time"] = ts.strftime("%Y-%m-%d %H:%M")

    info["commit_url"] = (info["url"] + "/commit/" + info["sha_plain"]) if info["url"] != "" else ""
    return info

def refText(info):
    # 'SunSpec', 'v0.8.1' or 'SunSpec, tag v0.8.1'
    parts = []
    if info["branch"] != "":
        parts.append(info["branch"])
    if info["tag"] != "" and info["tag"] != info["branch"]:
        parts.append("tag " + info["tag"])
    return ", ".join(parts)

if __name__ == "__main__":
    i = getGitInfo()
    print(i)
    print(refText(i))
