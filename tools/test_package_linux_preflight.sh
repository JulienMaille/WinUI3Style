#!/usr/bin/env bash
set -euo pipefail

root="$(mktemp -d)"
trap 'rm -rf "$root"' EXIT
repo="$root/source with spaces"
mkdir -p "$repo/tools" "$root/qt"
cp "$(dirname "$0")/package_linux.sh" "$repo/tools/"
printf 'original\n' >"$repo/source.txt"
printf 'ignored/\n' >"$repo/.gitignore"
git -C "$repo" init -q
git -C "$repo" add .
git -C "$repo" -c user.name=Test -c user.email=test@example.invalid \
    -c commit.gpgsign=false commit -qm fixture

run_package() {
    "$BASH" "$repo/tools/package_linux.sh" "$root/build" "$root/qt" "$root/output" \
        >"$root/stdout" 2>"$root/stderr"
}

printf 'modified\n' >>"$repo/source.txt"
if run_package || ! grep -q 'Commit all tracked and untracked' "$root/stderr"; then
    cat "$root/stderr" >&2
    exit 1
fi
git -C "$repo" show HEAD:source.txt >"$repo/source.txt"
printf 'untracked\n' >"$repo/extra.txt"
if run_package || ! grep -q 'Commit all tracked and untracked' "$root/stderr"; then
    cat "$root/stderr" >&2
    exit 1
fi
rm "$repo/extra.txt"
mkdir "$repo/ignored"
printf 'ignored\n' >"$repo/ignored/output.txt"
if run_package || ! grep -q 'Qt qmake tool missing' "$root/stderr"; then
    cat "$root/stderr" >&2
    exit 1
fi
