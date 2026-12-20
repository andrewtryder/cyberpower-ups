#!/usr/bin/env python3
"""Ensure pkg-config prefix expands via ${prefix} when relocated."""

import os
import subprocess
import sys
from pathlib import Path


def norm_path(path: Path | str) -> str:
    return os.path.normcase(os.path.normpath(str(path)))


def main() -> int:
    pkg_config = sys.argv[1] if len(sys.argv) > 1 else "pkg-config"
    root = Path(__file__).resolve().parent.parent
    build = root / "build-pc-test"
    prefix = build / "install-alt"
    subprocess.check_call(
        [
            "cmake",
            "-S",
            str(root),
            "-B",
            str(build),
            "-DCMAKE_BUILD_TYPE=Release",
            f"-DCMAKE_INSTALL_PREFIX={prefix}",
        ],
        cwd=root,
    )
    subprocess.check_call(["cmake", "--build", str(build), "--config", "Release"], cwd=root)
    subprocess.check_call(["cmake", "--install", str(build), "--config", "Release"], cwd=root)
    pc_path = prefix / "lib" / "pkgconfig" / "cyberpower-ups.pc"
    text = pc_path.read_text(encoding="utf-8")
    if "prefix=@" in text or "${prefix}" not in text:
        print("test_pkgconfig_reloc: expected relocatable ${prefix}", file=sys.stderr)
        return 1
    env = os.environ.copy()
    env["PKG_CONFIG_PATH"] = str(pc_path.parent)
    out = subprocess.check_output([pkg_config, "--cflags", "cyberpower-ups"], env=env, text=True)
    expected_include = norm_path(prefix / "include")
    cflag_paths = [norm_path(flag[2:]) for flag in out.split() if flag.startswith("-I")]
    if expected_include not in cflag_paths:
        print("test_pkgconfig_reloc: cflags path", file=sys.stderr)
        return 1
    print("test_pkgconfig_reloc: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())