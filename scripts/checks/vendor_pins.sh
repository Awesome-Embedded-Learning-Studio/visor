#!/usr/bin/env bash
# Vendor pin guard: a build must use the code the repository records.
#
# A submodule can drift two ways without anyone noticing -- checked out at a
# different commit than the index names, or carrying local edits. Either makes
# "we build zlib v1.3.1" a claim the tree no longer supports. This checks the
# pins the repository records against what is actually checked out, and checks
# that no worktree carries uncommitted changes.
#
# Only the optional image dependencies may be absent. Every profile uses aex.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."

fail() {
    echo "vendor pins: $*" >&2
    exit 1
}

checked=0
skipped=0
git ls-files --error-unmatch -- third_party/base/aex >/dev/null || fail "缺少 aex 子模块记录"

while read -r first second _; do
    # git prefixes the sha: " " in step with the index, "+" checked out at a
    # different commit, "-" not initialized, "U" merge conflict. read trims
    # the leading space, so the normal case arrives as a bare sha.
    case "$first" in
        -*)
            [[ "$second" != third_party/base/aex ]] || fail "aex 未初始化"
            echo "vendor pins: skip ${second} (not initialized)"
            skipped=$((skipped + 1))
            continue
            ;;
        U*)
            fail "${second} 处于合并冲突状态"
            ;;
    esac
    path="$second"

    [[ -d "$path/.git" || -f "$path/.git" ]] || fail "${path} 没有初始化"

    # The recorded pin is the gitlink in the index, which is what the next
    # commit will carry. `git submodule status` prints the checked-out commit,
    # so comparing its sha to HEAD would compare a value with itself.
    recorded=$(git ls-files -s -- "$path" | awk '{print $2}')
    [[ -n "$recorded" ]] || fail "${path} 不在 .gitmodules 的索引里"

    actual=$(git -C "$path" rev-parse HEAD)
    [[ "$actual" == "$recorded" ]] ||
        fail "${path} 检出在 ${actual}，仓库记录的是 ${recorded}"

    dirty=$(git -C "$path" status --porcelain)
    [[ -z "$dirty" ]] || fail "${path} 有未提交的改动：
${dirty}"

    checked=$((checked + 1))
done < <(git submodule status)

echo "vendor pins: ok (${checked} checked, ${skipped} not initialized)"
