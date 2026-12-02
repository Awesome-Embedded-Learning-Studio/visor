#!/usr/bin/env bash
# The configuration ladder's own judgments: the ways a build description can be
# right or wrong, checked by configuring throwaway build trees. Cheap enough to
# ride every acceptance run.
#
# Every case except the local-override ones runs with the personal file off, so
# the answer never depends on whoever happens to sit at the keyboard. The
# ladder itself is Python (tools/build-config/config_ladder.py); this script
# drives it through CMake, the way a builder does.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."

scratch="$PWD/build/config-check"
base_flags=(-S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DVISOR_LOCAL_CONFIG=OFF)

rm -rf "$scratch"
mkdir -p "$scratch/fixtures"

fail() {
    echo "config ladder: $*" >&2
    exit 1
}

configure() { # <case-name> [extra cmake flags...]; log at <scratch>/<case>.log
    local name="$1"
    shift
    cmake "${base_flags[@]}" "$@" -B "$scratch/$name" >"$scratch/$name.log" 2>&1
}

# 1. The defaults: every host, both subdirectories, image decoding off.
configure base || { cat "$scratch/base.log" >&2; fail "默认配置没能 configure"; }
grep -q 'visor config: fingerprint = ' "$scratch/base.log" || fail "默认配置没有打印指纹"
grep -q 'hosts = offscreen;posix;cinux;evdev;x11;wayland' "$scratch/base.log" ||
    fail "默认配置的宿主集不对"
grep -q 'desktop_fonts=OFF examples=ON image_png=OFF tests=ON' "$scratch/base.log" ||
    fail "默认配置的开关不对"

# 2. A profile names the difference: core-only drops X11 and Wayland, and the
#    test suite follows them off (it links every host).
configure core -DVISOR_PROFILE=core-only || {
    cat "$scratch/core.log" >&2
    fail "core-only 配置失败"
}
grep -q 'hosts = offscreen;posix;cinux;evdev$' "$scratch/core.log" ||
    fail "core-only 的宿主集不对"
grep -q 'desktop_fonts=OFF examples=OFF image_png=OFF tests=OFF' "$scratch/core.log" ||
    fail "core-only 的开关不对"

# 3. A profile that does not exist is refused, and the message lists the ones
#    that do.
if configure badprofile -DVISOR_PROFILE=nope; then
    fail "未知配置档没有被拦下"
fi
grep -q "没有配置档 'nope'" "$scratch/badprofile.log" || fail "未知配置档的报错措辞不对"

# 4. An unknown key is refused instead of silently falling back to a default,
#    and the error names the file it came from.
printf '[features]\nimage_pngg = true\n' >"$scratch/fixtures/bad-key.toml"
if configure badkey -DVISOR_LOCAL_CONFIG=ON \
    -DVISOR_LOCAL_FILE="$scratch/fixtures/bad-key.toml"; then
    fail "未登记的键没有被拦下"
fi
grep -q 'bad-key.toml' "$scratch/badkey.log" || fail "未登记的键没有点名来源文件"
grep -q 'features.image_pngg' "$scratch/badkey.log" || fail "未登记的键没有在报错里点名"

# 5. A wrong type is refused the same way: a feature is true or false, nothing
#    else. TOML would happily accept an integer here.
printf '[features]\ntests = 1\n' >"$scratch/fixtures/bad-type.toml"
if configure badtype -DVISOR_LOCAL_CONFIG=ON \
    -DVISOR_LOCAL_FILE="$scratch/fixtures/bad-type.toml"; then
    fail "类型错误的值没有被拦下"
fi
grep -q 'features.tests 必须是 true 或 false' "$scratch/badtype.log" ||
    fail "类型错误的报错措辞不对"

# 6. The personal file applies when it is on, and is ignored when it is off.
#    The fixture carries a # comment, which exercises the format's own syntax.
cat >"$scratch/fixtures/local.toml" <<'EOF'
# personal override used by the ladder judgment
[features]
examples = false
EOF
configure withlocal -DVISOR_LOCAL_CONFIG=ON -DVISOR_LOCAL_FILE="$scratch/fixtures/local.toml" ||
    { cat "$scratch/withlocal.log" >&2; fail "带个人覆盖的配置失败"; }
grep -q 'examples=OFF' "$scratch/withlocal.log" || fail "个人覆盖没有生效"
configure withoutlocal -DVISOR_LOCAL_FILE="$scratch/fixtures/local.toml" ||
    { cat "$scratch/withoutlocal.log" >&2; fail "关掉个人覆盖后配置失败"; }
grep -q 'examples=ON' "$scratch/withoutlocal.log" || fail "关掉个人覆盖后它仍然生效了"

# 7. A feature flag on the command line is refused with a warning, and the file
#    still wins.
configure dflag -DVISOR_ENABLE_TESTS=OFF || {
    cat "$scratch/dflag.log" >&2
    fail "命令行开关的配置失败"
}
grep -q '忽略命令行 -DVISOR_ENABLE_TESTS' "$scratch/dflag.log" || fail "命令行开关没有告警"
grep -q 'tests=ON' "$scratch/dflag.log" || fail "命令行开关覆盖了配置文件"

# 8. tests without every host is refused at configure time, in words, instead
#    of the link line failing on a missing target much later.
cat >"$scratch/fixtures/partial-hosts.toml" <<'EOF'
[target]
hosts = ["offscreen", "posix", "cinux", "evdev"]
EOF
if configure partial -DVISOR_LOCAL_CONFIG=ON \
    -DVISOR_LOCAL_FILE="$scratch/fixtures/partial-hosts.toml"; then
    fail "部分宿主集配 tests 没有被拦下"
fi
grep -q 'features.tests 要求全部宿主' "$scratch/partial.log" ||
    fail "部分宿主集的报错措辞不对"

# 9. The schema is the floor: base.toml names every feature, so a feature row
#    added to the schema without a default in base is a schema error, not a
#    silent fallback.
python3 - "$PWD" <<'PY' || fail "base.toml 没有覆盖 schema 里的每个功能"
import sys, tomllib
from pathlib import Path
repo = Path(sys.argv[1])
schema = tomllib.loads((repo / "config/schema.toml").read_text())
base = tomllib.loads((repo / "config/base.toml").read_text())
missing = [f["name"] for f in schema["features"] if f["name"] not in base["features"]]
if missing:
    sys.exit(f"config/base.toml 缺这些功能的默认值：{missing}")
PY

echo "config ladder: ok (9 cases)"
