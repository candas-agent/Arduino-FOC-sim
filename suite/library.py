"""Find the SimpleFOC library to test: a local checkout, or a GitHub repository and reference.

    ../Arduino-FOC                       a local checkout (tested as it is, uncommitted changes included)
    simplefoc/Arduino-FOC@dev            a branch or a tag
    simplefoc/Arduino-FOC@1a2b3c4d       a commit (full or abbreviated sha, abbreviated only if it is a branch tip)
    simplefoc/Arduino-FOC@pull/123       the head of a pull request
    dev, pull/123, master                short forms for simplefoc/Arduino-FOC

Remote references are fetched with git (depth 1) into the cache directory, one folder per resolved commit.
"""
import os
import re
import shutil
import subprocess
import sys

DEFAULT_REPO = "simplefoc/Arduino-FOC"


def _git(args, cwd=None):
    return subprocess.run(["git"] + args, cwd=cwd, check=True, capture_output=True, text=True).stdout.strip()


def resolve(spec, cache_dir):
    """Returns dict(path, label, repo, ref, sha). Fetches remote references into cache_dir."""
    if os.path.isdir(spec):
        path = os.path.abspath(spec)
        if not os.path.isdir(os.path.join(path, "src")):
            raise SystemExit("%s does not look like an Arduino-FOC checkout (no src/)" % spec)
        sha, dirty = "unknown", False
        try:
            sha = _git(["rev-parse", "HEAD"], cwd=path)
            dirty = bool(_git(["status", "--porcelain", "--", "src"], cwd=path))
        except (subprocess.CalledProcessError, FileNotFoundError):
            pass
        return {"path": path, "label": spec, "repo": "local", "ref": spec,
                "sha": sha + ("+local changes" if dirty else "")}
    if "@" in spec:
        repo, ref = spec.split("@", 1)
    else:
        repo, ref = DEFAULT_REPO, spec
    if not re.fullmatch(r"[\w.-]+/[\w.-]+", repo) or not re.fullmatch(r"[\w./-]+", ref):
        raise SystemExit("library spec not understood: %r (expected owner/repo@ref or a local path)" % spec)
    fetch_ref = ref + "/head" if re.fullmatch(r"pull/\d+", ref) else ref
    url = "https://github.com/%s.git" % repo
    os.makedirs(cache_dir, exist_ok=True)
    tmp = os.path.join(cache_dir, "_fetch")
    if not os.path.isdir(os.path.join(tmp, ".git")):
        os.makedirs(tmp, exist_ok=True)
        _git(["init", "-q"], cwd=tmp)
    try:
        _git(["fetch", "-q", "--depth", "1", url, fetch_ref], cwd=tmp)
    except subprocess.CalledProcessError:
        hint = " (a commit must be given by its full 40-character sha)" if re.fullmatch(r"[0-9a-f]{4,39}", ref) else ""
        sys.exit("cannot fetch %s from %s%s" % (ref, url, hint))
    sha = _git(["rev-parse", "FETCH_HEAD"], cwd=tmp)
    dest = os.path.join(cache_dir, "%s-%s" % (repo.replace("/", "_"), sha[:12]))
    if not os.path.isdir(os.path.join(dest, "src")):
        if os.path.isdir(dest):
            shutil.rmtree(dest)
        os.makedirs(dest)
        archive = subprocess.run(["git", "archive", "FETCH_HEAD"], cwd=tmp, check=True, capture_output=True).stdout
        subprocess.run(["tar", "-x", "-C", dest], input=archive, check=True)
    return {"path": dest, "label": spec, "repo": repo, "ref": ref, "sha": sha}
