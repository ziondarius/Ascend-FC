"""Update and play the checked-out branch without publishing or bumping its version."""
import re
import subprocess
import sys

sys.dont_write_bytecode = True
from finish import (ROOT, VERSION, engine_root, git, module_signature,
                    platform_build, rebuild, require, require_closed_editor)


def play():
    branch = git("branch", "--show-current")
    require(branch, "Check out the shared test branch first.")
    upstream = git("rev-parse", "--symbolic-full-name", "@{upstream}")
    require(upstream == "refs/remotes/origin/" + branch, "Check the branch's origin tracking settings.")
    require(not git("status", "--porcelain"), "Save local changes in Git before updating.")
    require_closed_editor()
    print(f"Checking origin/{branch} ...", flush=True)
    subprocess.run(["git", "fetch", "origin", "refs/heads/" + branch + ":" + upstream], check=True)
    tip = git("rev-parse", upstream)
    if git("rev-parse", "HEAD") != tip:
        require(subprocess.run(["git", "merge-base", "--is-ancestor", "HEAD", tip]).returncode == 0,
                "Local commits differ from GitHub. Reconcile them before testing.")
        subprocess.run(["git", "merge", "--ff-only", tip], check=True)
        # Use the updated build rules, even when the launcher itself has changed.
        sys.exit(subprocess.call([sys.executable, "-B", str(ROOT / "agent/play.py")]))

    subprocess.run(["git", "lfs", "pull"], check=True)
    version = VERSION.read_text().strip()
    require(re.fullmatch(r"0\.1\.\d+", version), "Invalid test version.")
    platform, binary_dir, _, _ = platform_build()
    editor = engine_root() / "Engine/Binaries" / platform / (
        "UnrealEditor.exe" if platform == "Win64" else "UnrealEditor.app/Contents/MacOS/UnrealEditor")
    require(editor.is_file(), "Set AFC_UE_ROOT to your Unreal 5.9 installation.")
    print(f"Ascend FC v{version} | {branch} | {tip[:12]} | {platform}", flush=True)
    receipt = binary_dir / "AscendFC.build"
    tree = git("rev-parse", "HEAD^{tree}")
    signature = module_signature(version)
    if not signature or not receipt.exists() or receipt.read_text() != tree + " " + signature:
        rebuild(version, tree)
    require(not git("status", "--porcelain") and git("rev-parse", "HEAD") == tip
            and git("branch", "--show-current") == branch
            and git("ls-remote", "origin", "refs/heads/" + branch).split()[:1] == [tip],
            "The checkout or GitHub changed while building. Launch again.")
    require_closed_editor()
    subprocess.Popen([str(editor), str(ROOT / "AscendFC.uproject"), "-game", "-windowed"],
                     stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                     start_new_session=sys.platform == "darwin")


if __name__ == "__main__":
    try:
        play()
    except (OSError, subprocess.CalledProcessError, ValueError, KeyError) as error:
        sys.exit(f"Could not start Ascend FC: {error}")
