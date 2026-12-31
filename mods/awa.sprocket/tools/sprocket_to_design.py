# -*- coding: utf-8 -*-
"""Sprocket .blueprint -> ArmorCreation design JSON wrapper around the C++ converter."""
import json
import os
import subprocess
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
EXE = os.path.join(ROOT, "cpp", "build", "sprocket_to_design.exe")


def convert(bp_path, template=None, out=None, name=None, force=False, **opts):
    """Run cpp/build/sprocket_to_design.exe and return the old Python result dict."""
    if not os.path.exists(EXE):
        raise RuntimeError("missing C++ converter: %s (run cpp/build.bat)" % EXE)
    if not out:
        raise ValueError("out path is required")
    out_dir = os.path.dirname(os.path.abspath(out))
    if out_dir:
        os.makedirs(out_dir, exist_ok=True)
    fd, meta_path = tempfile.mkstemp(prefix=".sprocket_meta_", suffix=".json", dir=out_dir or None)
    os.close(fd)
    cmd = [EXE, bp_path, "-o", out, "--info-out", meta_path]
    if name:
        cmd += ["--name", str(name)]
    if opts.get("align"):
        cmd += ["--align", str(opts["align"])]
    if opts.get("planar_tol") is not None:
        cmd += ["--planar-tol", repr(float(opts["planar_tol"]))]
    if opts.get("material"):
        cmd += ["--material", str(opts["material"])]
    if opts.get("joint") is not None:
        cmd += ["--joint", repr(float(opts["joint"]))]
    if opts.get("frames_dir"):
        cmd += ["--frames-dir", str(opts["frames_dir"])]
    if force:
        cmd += ["--force"]
    try:
        proc = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace")
        info = {}
        if os.path.exists(meta_path) and os.path.getsize(meta_path) > 0:
            with open(meta_path, encoding="utf-8") as f:
                info = json.load(f)
    finally:
        try:
            os.remove(meta_path)
        except OSError:
            pass
    info.setdefault("warnings", [])
    info.setdefault("errors", [])
    info.setdefault("parts", [])
    info["written"] = bool(info.get("written") and os.path.exists(out))
    info["returncode"] = proc.returncode
    info["stdout"] = proc.stdout
    info["stderr"] = proc.stderr
    if proc.returncode != 0 and not info["errors"]:
        msg = (proc.stderr or proc.stdout or "converter failed").strip().splitlines()
        info["errors"] = [msg[-1][:160] if msg else "converter failed"]
    if info["written"]:
        with open(out, encoding="utf-8") as f:
            info["design"] = json.load(f)
    else:
        info["design"] = None
    return info