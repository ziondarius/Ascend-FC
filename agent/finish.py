"""Publish a reviewed, staged Ascend FC iteration from the Mac editor checkout."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)
VERSION = Path("Config/AscendVersion.txt")
BIN = Path("Binaries/Mac")
MODULE = BIN / "libUnrealEditor-AscendFC.dylib"


def git(*args):
    return subprocess.check_output(["git", *args], text=True).strip()


def require(condition, message):
    if not condition:
        sys.exit("NOT READY: " + message)


def check_workspace():
    require(not git("diff", "--name-only"), "Review unstaged changes first.")
    require(not git("ls-files", "--others", "--exclude-standard"),
            "Review untracked files; stage only intended changes.")


def rebuild(version):
    engine = Path(os.environ.get("AFC_UE_ROOT", "/Users/Shared/Epic Games/UE_5.9"))
    build = engine / "Engine/Build/BatchFiles/Mac/Build.sh"
    require(build.is_file(), "Set AFC_UE_ROOT to the Unreal 5.9 installation.")
    session = subprocess.run(["pgrep", "-if", r"UnrealEditor.*AscendFC"], check=False)
    require(session.returncode == 1, "Save and close the Ascend FC editor before rebuilding.")
    args = [str(build), "AscendFCEditor", "Mac", "Development",
            "-Project=" + str(ROOT / "AscendFC.uproject"), "-WaitMutex", "-NoHotReloadFromIDE"]
    subprocess.run(args + ["-Clean"], check=True)
    # Remove only this project's generated editor module and numbered reload copies.
    for path in BIN.glob("libUnrealEditor-AscendFC*.dylib"):
        if re.fullmatch(r"libUnrealEditor-AscendFC(-\d+)?\.dylib", path.name):
            path.unlink()
    subprocess.run(args, check=True)
    manifest = json.loads((BIN / "UnrealEditor.modules").read_text())
    require(manifest["Modules"]["AscendFC"] == MODULE.name and
            list(BIN.glob("libUnrealEditor-AscendFC*.dylib")) == [MODULE],
            "Expected exactly one current editor module.")
    label = "AFC TEST VERSION " + version
    data = MODULE.read_bytes()
    require(any(label.encode(enc) in data for enc in ("utf-16-le", "utf-32-le", "utf-8")),
            "Rebuilt module does not contain the expected HUD label.")


def main():
    require(len(sys.argv) == 2 and sys.argv[1].strip(), 'Usage: python3 agent/finish.py "Commit subject"')
    branch = git("branch", "--show-current")
    require(branch, "Check out the intended branch first.")
    head = git("rev-parse", "HEAD")
    ref = "refs/heads/" + branch
    remote = git("ls-remote", "origin", ref).split()
    require(not remote or remote[0] == head, "Reconcile branch with origin before publishing.")
    check_workspace()
    paths = set(git("diff", "--cached", "--name-only").splitlines()) - {str(VERSION)}
    require(paths, "Stage the intended iteration first.")
    previous = git("show", "HEAD:" + str(VERSION))
    require(re.fullmatch(r"0\.1\.\d+", previous), "Invalid committed version.")
    version = "0.1." + str(int(previous.split(".")[-1]) + 1)
    require(VERSION.read_text().strip() in (previous, version), "Unexpected version edit.")
    VERSION.write_text(version + "\n")
    git("add", "--", str(VERSION))
    git("diff", "--cached", "--check")
    tree = git("write-tree")
    rebuild(version)
    check_workspace()
    require(git("write-tree") == tree and git("rev-parse", "HEAD") == head
            and git("branch", "--show-current") == branch, "Checkout changed during build.")
    subprocess.run(["git", "commit", "-m", sys.argv[1]], check=True)
    commit = git("rev-parse", "HEAD")
    require(git("rev-parse", "HEAD^{tree}") == tree, "Commit differs from build; review hooks.")
    subprocess.run(["git", "push", "origin", commit + ":" + ref], check=True)
    require(git("ls-remote", "origin", ref).split()[0] == commit and
            git("rev-parse", "HEAD") == commit and not git("status", "--porcelain"),
            "Verify remote and local checkout.")
    print(f"Built and pushed AFC {version} on {branch} at {commit}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.CalledProcessError, ValueError, KeyError) as error:
        sys.exit(f"NOT READY: {error}")
