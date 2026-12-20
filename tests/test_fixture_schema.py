#!/usr/bin/env python3
"""Validate checked-in JSON fixtures parse and match expected schema keys."""

import json
import os
import sys
from pathlib import Path


def fixtures_root() -> Path:
    env = os.environ.get("CPUPS_FIXTURES_DIR")
    if env:
        return Path(env)
    return Path(__file__).resolve().parent.parent / "fixtures"


def load_json(path: Path) -> dict:
    with path.open(encoding="utf-8") as fh:
        return json.load(fh)


def main() -> int:
    root = fixtures_root()
    synthetic = root / "synthetic_status.json"
    if not synthetic.is_file():
        print(f"test_fixture_schema: missing {synthetic}", file=sys.stderr)
        return 1
    data = load_json(synthetic)
    devices = data.get("devices")
    if not isinstance(devices, list) or not devices:
        print("test_fixture_schema: synthetic_status.json devices[]", file=sys.stderr)
        return 1
    status = devices[0].get("status", {})
    if status.get("error") != "UPS_ERR_SUCCESS":
        print("test_fixture_schema: synthetic error field", file=sys.stderr)
        return 1
    raw = status.get("raw", "")
    if not raw.endswith("\r"):
        print("test_fixture_schema: synthetic raw must end with CR", file=sys.stderr)
        return 1

    manifest = root / "hid" / "cp1500pfclcda" / "manifest.json"
    if not manifest.is_file():
        print(f"test_fixture_schema: missing {manifest}", file=sys.stderr)
        return 1
    load_json(manifest)

    report07 = root / "hid" / "cp1500pfclcda" / "report_07_online.json"
    rep = load_json(report07)
    if rep.get("expected", {}).get("cycle_count") != 10:
        print("test_fixture_schema: report_07 cycle_count", file=sys.stderr)
        return 1

    print("test_fixture_schema: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())