#!/usr/bin/env python3
"""Build the isolated classic or experimental native Wii U controller firmware."""
import argparse
import json
from pathlib import Path
import subprocess

HERE = Path(__file__).resolve().parent
UPSTREAM = "https://github.com/MaxLiebe/wii-gamepad-adapter.git"
REV = "18d633debcbabc4f744899a4af5f342060f72f5e"
WM_REV = "a4af1d16869be9da08a9ed5081e3ffabd2511f41"
BP_REV = "80d6314e46f871719fbb4b721a2cc02227c4f369"

def run(*args, cwd=None):
    subprocess.run(args, cwd=cwd, check=True)

def revision(path):
    return subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=path, text=True).strip()

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--profile", choices=["pro", "classic"], default="pro")
    p.add_argument("--workdir", type=Path, required=True, help="New directory; never overwrites an existing checkout")
    p.add_argument("--prepare-only", action="store_true")
    args = p.parse_args()
    work = args.workdir.resolve()
    if work.exists():
        p.error("workdir already exists; choose a new path")
    run("git", "clone", UPSTREAM, str(work))
    run("git", "checkout", "--detach", REV, cwd=work)
    run("git", "submodule", "update", "--init", "--recursive", cwd=work)
    wm = work / "external/wiimote-anything"
    bp = work / "external/bluepad32"
    if revision(work) != REV or revision(wm) != WM_REV or revision(bp) != BP_REV:
        raise RuntimeError("Pinned source revision mismatch")
    if args.profile == "pro":
        files = {}
        for rule in json.loads((HERE / "pro-patches.json").read_text()):
            path = work / rule["path"]
            current = files.get(path, path.read_text())
            if current.count(rule["old"]) != 1:
                raise RuntimeError(f"Patch anchor mismatch: {path}")
            files[path] = current.replace(rule["old"], rule["replacement"], 1)
        for path, content in files.items():
            path.write_text(content)
        run("make", "-C", str(wm / "tests"), "proto")
        test = work / "test_ogx_wiiu_pro"
        run("cc", "-std=gnu11", "-Wall", "-Wextra", "-Werror",
            "-I" + str(wm / "include"), "-I" + str(wm / "src"),
            str(HERE / "test_pro.c"), str(wm / "src/wiimote_ext.c"),
            str(wm / "src/wiimote_crypto.c"), str(wm / "src/wiimote_proto.c"),
            "-o", str(test))
        run(str(test))
    if not args.prepare_only:
        run("idf.py", "set-target", "esp32", cwd=work)
        run("idf.py", "build", cwd=work)
    print(f"Prepared {args.profile} profile at {work}; no device was flashed.")

if __name__ == "__main__":
    main()
