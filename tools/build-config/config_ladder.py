#!/usr/bin/env python3
"""Merge visor's build configuration and emit it as CMake definitions.

The ladder, lowest priority first:

    config/base.toml                        every key's default, tracked
    config/profiles/<VISOR_PROFILE>.toml    a named profile, tracked
    visor.local.toml                        a personal override, gitignored

A key missing from a layer keeps the value the layer below gave it, so a
profile writes only what it changes. Every key is checked against
config/schema.toml before it is applied; an unknown key or a wrong type is an
error that names the file and line it came from, never a silent default.

The output is a CMake fragment of set() calls. CMake does no text processing of
its own: it includes the fragment and reads plain variables.

Standard library only (tomllib since 3.11), so configure needs nothing beyond
python3 on the machine.
"""

from __future__ import annotations

import argparse
import hashlib
import sys
import tomllib
from pathlib import Path
from typing import Any


class ConfigError(Exception):
    """A build description that cannot be used, with a human-readable cause."""


def load_toml(path: Path, label: str) -> dict[str, Any]:
    """Read one TOML file, reporting a parse failure by file and line."""
    try:
        with path.open("rb") as stream:
            return tomllib.load(stream)
    except tomllib.TOMLDecodeError as exc:
        raise ConfigError(f"{label}: TOML 解析失败：{exc}") from exc
    except OSError as exc:
        raise ConfigError(f"{label}: 读不了文件：{exc}") from exc


def load_schema(repo: Path) -> dict[str, Any]:
    schema = load_toml(repo / "config" / "schema.toml", "config/schema.toml")
    for key in ("hosts", "test_hosts", "features"):
        if key not in schema:
            raise ConfigError(f"config/schema.toml: 缺少 {key}")
    return schema


def merge_into(base: dict[str, Any], layer: dict[str, Any], label: str,
               schema: dict[str, Any]) -> list[str]:
    """Fold one layer into the running merge; return the keys it changed."""
    allowed_sections = {"target", "features"}
    for section, body in layer.items():
        if section not in allowed_sections:
            raise ConfigError(
                f"{label}: 未登记的小节 [{section}]，可用：{sorted(allowed_sections)}")
        if not isinstance(body, dict):
            raise ConfigError(f"{label}: [{section}] 必须是表")
        for key, value in body.items():
            check_key(section, key, value, label, schema)
            base.setdefault(section, {})[key] = value
    return [f"{s}.{k}" for s, body in layer.items() for k in body]


def check_key(section: str, key: str, value: Any, label: str,
              schema: dict[str, Any]) -> None:
    """Refuse anything outside the schema, quoting the offender by name."""
    if section == "target":
        if key != "hosts":
            raise ConfigError(f"{label}: 未登记的键 target.{key}")
        if not isinstance(value, list) or not all(isinstance(h, str) for h in value):
            raise ConfigError(f"{label}: target.hosts 必须是字符串数组")
        known = set(schema["hosts"])
        unknown = [h for h in value if h not in known]
        if unknown:
            raise ConfigError(
                f"{label}: target.hosts 里的 {unknown} 不是已知宿主，可用：{schema['hosts']}")
        return

    # features.<name>: a boolean whose row exists in the schema.
    row = next((f for f in schema["features"] if f["name"] == key), None)
    if row is None:
        names = [f["name"] for f in schema["features"]]
        raise ConfigError(f"{label}: 未登记的键 features.{key}，可用：{names}")
    if not isinstance(value, bool):
        raise ConfigError(f"{label}: features.{key} 必须是 true 或 false，读到 {value!r}")


def resolve(repo: Path, profile: str | None, local_file: Path | None) -> dict[str, Any]:
    """Walk the ladder and return the merged configuration plus its provenance."""
    schema = load_schema(repo)
    merged: dict[str, Any] = {"target": {}, "features": {}}
    layers: list[str] = []

    base = load_toml(repo / "config" / "base.toml", "config/base.toml")
    merge_into(merged, base, "config/base.toml", schema)
    layers.append("base")

    if profile:
        profile_path = repo / "config" / "profiles" / f"{profile}.toml"
        if not profile_path.is_file():
            available = sorted(p.stem for p in (repo / "config" / "profiles").glob("*.toml"))
            raise ConfigError(f"没有配置档 {profile!r}，可用：{available}")
        changed = merge_into(merged, load_toml(profile_path, f"config/profiles/{profile}.toml"),
                             f"config/profiles/{profile}.toml", schema)
        if not changed:
            print(f"visor config: 警告，配置档 {profile!r} 没有改动任何键", file=sys.stderr)
        layers.append(f"profile:{profile}")

    if local_file is not None and local_file.is_file():
        # The label travels into the generated CMake (set() and message()
        # arguments). CMake reads a backslash inside a quoted argument as the
        # start of an escape, so a Windows path like C:\Users breaks the
        # configure with a syntax error. Forward slashes read the same and
        # parse clean; the Path itself still opens the file either way.
        local_label = local_file.as_posix()
        merge_into(merged, load_toml(local_file, local_label), local_label, schema)
        layers.append(f"local:{local_label}")

    # Every feature has a default in the schema, so a layer that never names it
    # still yields a value. base.toml is expected to carry them too; the schema
    # is the floor, not a substitute.
    for row in schema["features"]:
        merged["features"].setdefault(row["name"], row["default"])

    hosts = merged["target"].get("hosts", [])
    if merged["features"]["tests"]:
        missing = [h for h in schema["test_hosts"] if h not in hosts]
        if missing:
            raise ConfigError(
                f"features.tests 要求全部宿主，缺 {missing}。"
                "把 features.tests 设为 false，或把这些宿主加回 target.hosts。")

    for row in schema["features"]:
        if not merged["features"][row["name"]]:
            continue
        for rel in row.get("requires_files", []):
            if not (repo / rel).is_file():
                raise ConfigError(
                    f"features.{row['name']} 需要 {rel}，但文件不存在。"
                    "先运行 git submodule update --init --recursive。")

    merged["_layers"] = layers
    merged["_profile"] = profile or "base"
    return merged


def fingerprint(merged: dict[str, Any]) -> str:
    """Eight hex characters over what the build actually reads: hosts and switches."""
    canonical = "|".join(
        [",".join(merged["target"]["hosts"])]
        + [f"{k}={str(merged['features'][k]).lower()}" for k in sorted(merged["features"])]
    )
    return hashlib.sha256(canonical.encode()).hexdigest()[:8]


def emit_cmake(merged: dict[str, Any]) -> str:
    """Render the merge as CMake set() calls. CMake reads, never parses."""
    hosts = ";".join(merged["target"]["hosts"])
    lines = [
        "# Generated by tools/build-config/config_ladder.py. Do not edit.",
        f'set(VISOR_HOSTS "{hosts}")',
        f'set(VISOR_CONFIG_PROFILE_NAME "{merged["_profile"]}")',
        f'set(VISOR_CONFIG_LAYERS "{";".join(merged["_layers"])}")',
        f'set(VISOR_CONFIG_FINGERPRINT "{fingerprint(merged)}")',
    ]
    for name in sorted(merged["features"]):
        var = f"VISOR_ENABLE_{name.upper()}"
        lines.append(f'set({var} "{"ON" if merged["features"][name] else "OFF"}")')
    # One summary line per fact, for CMake to echo at configure time. CMake
    # reads these from the fragment, not from the script's stderr: a stderr
    # capture is a CMake list, and a hosts line's semicolons would split it.
    switches = " ".join(f"{k}={'ON' if v else 'OFF'}"
                        for k, v in sorted(merged["features"].items()))
    lines += [
        f'set(VISOR_CONFIG_SUMMARY_LAYERS "{";".join(merged["_layers"])}")',
        f'set(VISOR_CONFIG_SUMMARY_HOSTS "{hosts}")',
        f'set(VISOR_CONFIG_SUMMARY_SWITCHES "{switches}")',
        f'set(VISOR_CONFIG_SUMMARY_FINGERPRINT "{fingerprint(merged)}")',
    ]
    return "\n".join(lines) + "\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--repo", type=Path, required=True, help="repository root")
    parser.add_argument("--profile", default=None, help="profile name under config/profiles")
    parser.add_argument("--local", type=Path, default=None,
                        help="personal override file; omitted means none")
    parser.add_argument("--out", type=Path, required=True, help="CMake fragment to write")
    args = parser.parse_args(argv)

    try:
        # CMake passes --profile "" when none is selected; treat the empty
        # string as "no profile" rather than as a profile named nothing.
        merged = resolve(args.repo, args.profile or None, args.local)
    except ConfigError as exc:
        print(f"visor config: 错误：{exc}", file=sys.stderr)
        return 1

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(emit_cmake(merged), encoding="utf-8")

    return 0


if __name__ == "__main__":
    sys.exit(main())
