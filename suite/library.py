"""Find the SimpleFOC library to test: a local checkout, or a GitHub repository and reference.

    ../Arduino-FOC                       a local checkout (tested as it is, uncommitted changes included)
    simplefoc/Arduino-FOC@dev            a branch or a tag
    simplefoc/Arduino-FOC@1a2b3c4d       a commit (full or abbreviated sha, abbreviated only if it is a branch tip)
    simplefoc/Arduino-FOC@pull/123       the head of a pull request
    dev, pull/123, master                short forms for simplefoc/Arduino-FOC
    dev+pull/123                         the second reference merged into the first one, as GitHub would do it: tests an
                                         old pull request against today's dev, without the changes made since it was opened

    dev+harmless/clock_read_more         dev with one of the changes of selftest/harmless.yaml, which must fail no test

Remote references are fetched with git (depth 1) into the cache directory, one folder per resolved commit.
"""
import hashlib
import os
import re
import shutil
import subprocess
import sys

DEFAULT_REPO = "simplefoc/Arduino-FOC"


def _git(args, cwd=None):
    return subprocess.run(["git"] + args, cwd=cwd, check=True, capture_output=True, text=True).stdout.strip()


def short(sha):
    """A sha for a report: 10 characters, of each of the two for a merge."""
    return "+".join(x[:10] for x in sha.split("+"))


def _remote_ref(ref):
    return ref + "/head" if re.fullmatch(r"pull/\d+", ref) else ref


class Conflict(SystemExit):
    """The two references do not merge: .files are the files in conflict, .head the commit of the second one."""
    def __init__(self, spec, files, head):
        super().__init__("%s: merge conflict in %s" % (spec, ", ".join(files)))
        self.files, self.head = files, head


def merge(repo, base, ref, cache_dir, ignore=lambda path: False):
    """Merges ref into base without touching a work tree. Returns dict(tmp: git directory, base, head: full shas, tree,
    conflicts: files solved with the version of ref because ignore(file) says that they do not matter here)."""
    tmp = os.path.join(cache_dir, "_merge-" + repo.replace("/", "_"))
    if not os.path.isdir(os.path.join(tmp, "objects")):
        os.makedirs(tmp, exist_ok=True)
        _git(["init", "-q", "--bare"], cwd=tmp)
    if "origin" not in _git(["remote"], cwd=tmp).split():
        _git(["remote", "add", "origin", "https://github.com/%s.git" % repo], cwd=tmp)
    shas = []
    for r in (base, ref):
        try:  # the whole history, a merge needs the common ancestor; the files are downloaded when needed
            _git(["fetch", "-q", "--filter=blob:none", "origin", _remote_ref(r)], cwd=tmp)
        except subprocess.CalledProcessError:
            sys.exit("cannot fetch %s from %s" % (r, repo))
        shas.append(_git(["rev-parse", "FETCH_HEAD"], cwd=tmp))
    r = subprocess.run(["git", "merge-tree", "--write-tree", "--name-only", "--no-messages"] + shas, cwd=tmp,
                       capture_output=True, text=True)
    if r.returncode not in (0, 1) or not r.stdout.strip():
        sys.exit("cannot merge %s into %s (git 2.38 or later is needed): %s" % (ref, base, r.stderr.strip()))
    tree, files = r.stdout.split("\n")[0], sorted(set(r.stdout.split("\n")[1:]) - {""})
    if any(not ignore(f) for f in files):
        raise Conflict("%s@%s+%s" % (repo, base, ref), files, shas[1])
    if files:
        env = dict(os.environ, GIT_INDEX_FILE=os.path.join(tmp, "index-%d" % os.getpid()))
        subprocess.run(["git", "read-tree", tree], cwd=tmp, check=True, env=env)
        for f in files:
            entry = _git(["ls-tree", shas[1], "--", f], cwd=tmp)
            args = ["--cacheinfo", ",".join(entry.split()[i] for i in (0, 2)) + "," + f] if entry else ["--force-remove", f]
            subprocess.run(["git", "update-index", "--add"] + args, cwd=tmp, check=True, env=env)
        tree = subprocess.run(["git", "write-tree"], cwd=tmp, check=True, env=env, capture_output=True, text=True).stdout.strip()
        os.remove(env["GIT_INDEX_FILE"])
    return {"tmp": tmp, "base": shas[0], "head": shas[1], "tree": tree, "conflicts": files}


def changed(repo, base, head, cache_dir):
    """Files changed by head since it left base (both already fetched by merge)."""
    return _git(["diff", "--name-only", "%s...%s" % (base, head)],
                cwd=os.path.join(cache_dir, "_merge-" + repo.replace("/", "_"))).splitlines()


def not_compiled(path):
    """A file of the library that no test of the suites compiles."""
    import path_filter
    return not path_filter.relevant([path]) and not path_filter.stm32([path]) and not path_filter.avr([path]) and not path_filter.esp32([path])


def _extract(git_dir, tree, dest):
    """Writes the files of a commit or a tree to dest, unless they are already there."""
    if os.path.isdir(os.path.join(dest, "src")):
        return
    part = "%s.%d.part" % (dest, os.getpid())  # complete or not there: a run stopped here leaves nothing behind
    os.makedirs(part)
    try:
        archive = subprocess.run(["git", "archive", tree], cwd=git_dir, check=True, capture_output=True).stdout
        subprocess.run(["tar", "-x", "-C", part], input=archive, check=True)
        if os.path.isdir(dest):
            shutil.rmtree(dest)
        os.rename(part, dest)
    finally:
        shutil.rmtree(part, ignore_errors=True)


def harmless():
    """{name: change} of selftest/harmless.yaml."""
    import yaml
    with open(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "selftest", "harmless.yaml"), encoding="utf-8") as f:
        return {c["name"]: c for c in yaml.safe_load(f)["harmless"]}


def _with_harmless(spec, base, name, cache_dir):
    """The library `base` (see resolve) with the harmless change `name`."""
    c = harmless().get(name) or sys.exit("no harmless change %r in selftest/harmless.yaml" % name)
    lib = resolve(base, cache_dir)
    with open(os.path.join(lib["path"], c["file"]), encoding="utf-8", newline="") as f:
        text = f.read()
    if text.count(c["old"]) != 1:
        sys.exit("harmless change %s: its text is not found once in %s (library changed?)" % (name, c["file"]))
    text = text.replace(c["old"], c["new"])
    dest = os.path.join(cache_dir, "%s-%s-%s" % (os.path.basename(lib["path"]), name, hashlib.sha1(text.encode()).hexdigest()[:8]))
    if not os.path.isdir(dest):
        part = "%s.%d.part" % (dest, os.getpid())
        shutil.copytree(lib["path"], part)
        with open(os.path.join(part, c["file"]), "w", encoding="utf-8", newline="") as f:
            f.write(text)
        os.rename(part, dest)
    return dict(lib, path=dest, label=spec, ref=lib["ref"] + "+harmless/" + name, sha=lib["sha"] + "+harmless/" + name)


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
    if not re.fullmatch(r"[\w.-]+/[\w.-]+", repo) or not re.fullmatch(r"[\w./-]+(\+[\w./-]+)?", ref):
        raise SystemExit("library spec not understood: %r (expected owner/repo@ref or a local path)" % spec)
    if "+harmless/" in ref:
        base, name = ref.split("+harmless/")
        return _with_harmless(spec, "%s@%s" % (repo, base), name, cache_dir)
    if "+" in ref:
        m = merge(repo, *ref.split("+"), cache_dir, ignore=not_compiled)
        dest = os.path.join(cache_dir, "%s-merge-%s" % (repo.replace("/", "_"), m["tree"][:12]))
        _extract(m["tmp"], m["tree"], dest)
        return {"path": dest, "label": spec, "repo": repo, "ref": ref, "sha": m["base"] + "+" + m["head"]}
    fetch_ref = _remote_ref(ref)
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
    _extract(tmp, "FETCH_HEAD", dest)
    return {"path": dest, "label": spec, "repo": repo, "ref": ref, "sha": sha}
