"""Clean-build, version, commit, and publish a staged Ascend FC iteration."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)
VERSION = Path("Config/AscendVersion.txt")
VERSION_GIT_PATH = VERSION.as_posix()


def platform_build():
    if sys.platform == "win32":
        return "Win64", Path("Binaries/Win64"), "UnrealEditor-AscendFC.dll", "UnrealEditor-AscendFC*.dll"
    if sys.platform == "darwin":
        return "Mac", Path("Binaries/Mac"), "libUnrealEditor-AscendFC.dylib", "libUnrealEditor-AscendFC*.dylib"
    raise RuntimeError("The finish workflow supports macOS and Windows hosts only.")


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
    target_platform, binary_dir, module_name, module_glob = platform_build()
    candidates = []
    if os.environ.get("AFC_UE_ROOT"):
        candidates.append(Path(os.environ["AFC_UE_ROOT"]))
    elif sys.platform == "win32":
        candidates.extend([
            Path.home() / "Epic Games/UE_5.9",
            Path(os.environ.get("PROGRAMFILES", r"C:\Program Files")) / "Epic Games/UE_5.9",
        ])
    else:
        candidates.append(Path("/Users/Shared/Epic Games/UE_5.9"))
    engine = next((candidate for candidate in candidates
                   if (candidate / "Engine/Build/BatchFiles/Build.bat").is_file()
                   or (candidate / "Engine/Build/BatchFiles/Mac/Build.sh").is_file()), None)
    require(engine is not None, "Set AFC_UE_ROOT to the Unreal 5.9 installation.")
    build = engine / ("Engine/Build/BatchFiles/Build.bat" if sys.platform == "win32"
                      else "Engine/Build/BatchFiles/Mac/Build.sh")
    require(build.is_file(), "The platform-specific Unreal build tool was not found.")
    if sys.platform == "win32":
        powershell = ("$ErrorActionPreference = 'Stop'; try { "
                      "$match = Get-CimInstance Win32_Process -Filter \"Name = 'UnrealEditor.exe'\" "
                      "| Where-Object { $_.CommandLine -and $_.CommandLine -match '(?i)AscendFC\\.uproject' }; "
                      "if ($match) { exit 0 } else { exit 1 } } catch { exit 2 }")
        session = subprocess.run(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command", powershell], check=False)
    else:
        session = subprocess.run(["pgrep", "-if", r"UnrealEditor.*AscendFC"], check=False)
    require(session.returncode == 1, "Save and close the Ascend FC editor before rebuilding.")
    args = ["AscendFCEditor", target_platform, "Development",
            "-Project=" + str(ROOT / "AscendFC.uproject"), "-WaitMutex", "-NoHotReloadFromIDE"]
    if sys.platform == "win32":
        def run_build(extra):
            command = f'call "{build}" {subprocess.list2cmdline(args + extra)}'
            subprocess.run(command, shell=True, check=True)
    else:
        def run_build(extra):
            subprocess.run([str(build), *args, *extra], check=True)
    run_build(["-Clean"])
    # Remove only this project's generated editor module and numbered reload copies.
    for path in binary_dir.glob(module_glob):
        if re.fullmatch(r"(?:UnrealEditor-AscendFC|libUnrealEditor-AscendFC)(?:-\d+)?\.(?:dll|dylib)", path.name):
            path.unlink()
    run_build([])
    module = binary_dir / module_name
    manifest = json.loads((binary_dir / "UnrealEditor.modules").read_text())
    generated = sorted(path for path in binary_dir.glob(module_glob)
                       if re.fullmatch(r"(?:UnrealEditor-AscendFC|libUnrealEditor-AscendFC)(?:-\d+)?\.(?:dll|dylib)", path.name))
    require(manifest["Modules"]["AscendFC"] == module.name and generated == [module],
            "Expected exactly one current editor module.")
    label = "AFC TEST VERSION " + version
    data = module.read_bytes()
    require(any(label.encode(enc) in data for enc in ("utf-16-le", "utf-32-le", "utf-8")),
            "Rebuilt module does not contain the expected HUD label.")


def main():
    require(len(sys.argv) == 2 and sys.argv[1].strip(), 'Usage: python3 agent/finish.py "Commit subject"')
    branch = git("branch", "--show-current")
    require(branch, "Check out the intended branch first.")
    head = git("rev-parse", "HEAD")
    ref = "refs/heads/" + branch
    remote = git("ls-remote", "origin", ref).split()
    if remote and remote[0] != head:
        ancestry = subprocess.run(["git", "merge-base", "--is-ancestor", remote[0], head], check=False)
        require(ancestry.returncode == 0, "Reconcile branch with origin before publishing.")
    check_workspace()
    paths = set(git("diff", "--cached", "--name-only").splitlines()) - {VERSION_GIT_PATH}
    require(paths, "Stage the intended iteration first.")
    previous = git("show", "HEAD:" + VERSION_GIT_PATH)
    require(re.fullmatch(r"0\.1\.\d+", previous), "Invalid committed version.")
    version = "0.1." + str(int(previous.split(".")[-1]) + 1)
    require(VERSION.read_text().strip() in (previous, version), "Unexpected version edit.")
    VERSION.write_text(version + "\n")
    git("add", "--", VERSION_GIT_PATH)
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
    target_platform, _, _, _ = platform_build()
    print(f"Built and pushed AFC {version} for {target_platform} on {branch} at {commit}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.CalledProcessError, ValueError, KeyError) as error:
        sys.exit(f"NOT READY: {error}")
