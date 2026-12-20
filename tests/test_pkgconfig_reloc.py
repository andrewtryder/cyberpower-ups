#!/usr/bin/env python3
"""Ensure pkg-config prefix expands via ${prefix} when relocated."""

import os
import re
import subprocess
import sys
from pathlib import Path


def main() -> int:
    root = Path(__file__).resolve().parent.parent
    build = root / "build-pc-test"
    prefix = build / "install-alt"
    subprocess.check_call(
        ["cmake", "-S", str(root), "-B", str(build), f"-DCMAKE_INSTALL_PREFIX={prefix}"],
        cwd=root,
    )
    subprocess.check_call(["cmake", "--build", str(build)], cwd=root)
    subprocess.check_call(["cmake", "--install", str(build)], cwd=root)
    pc_path = prefix / "lib" / "pkgconfig" / "cyberpower-ups.pc"
    text = pc_path.read_text(encoding="utf-8")
    if "prefix=@" in text or "${prefix}" not in text:
        print("test_pkgconfig_reloc: expected relocatable ${prefix}", file=sys.stderr)
        return 1
    env = os.environ.copy()
    env["PKG_CONFIG_PATH"] = str(pc_path.parent)
    out = subprocess.check_output(["pkg-config", "--cflags", "cyberpower-ups"], env=env, text=True)
    if str(prefix / "include") not in out.replace("-I", ""):
        print("test_pkgconfig_reloc: cflags path", file=sys.stderr)
        return 1
    print("test_pkgconfig_reloc: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())