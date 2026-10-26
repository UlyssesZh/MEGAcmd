#!/bin/bash
# Prepares a vcpkg checkout at the builtin-baseline of this repository's vcpkg.json.
#
# Each baseline gets its own folder, vcpkg_<first 8 characters of the commit>, created
# as a git worktree of a shared clone (vcpkg_git). A folder never moves to another
# commit, so the vcpkg tool, its helper scripts and the port versions are always the
# ones of that baseline, whatever other builds on the machine use. Nothing here is
# specific to one app: builds of different apps can share the same DIR, as long as
# they take the same lock.
#
# Folders not used for --keep-days days are removed. They are recreated on demand.
#
# Usage:
#   prepare_vcpkg.sh [--base DIR] [--keep-days N]   prepare, then print VCPKG_ROOT=,
#                                                   VCPKG_COMMIT= and VCPKG_DOWNLOADS=
#   prepare_vcpkg.sh [--base DIR] --clean-build-dirs
#                                                   remove buildtrees and packages from
#                                                   the folder of the current baseline
#
# DIR defaults to the parent of the repository. Not safe to run twice at the same time
# on the same DIR: callers serialize it (Jenkins wraps it in a lock).
set -e

repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
base="$(dirname "$repo")"
keep_days=180
clean_build_dirs=0

while [ $# -gt 0 ]; do
    case "$1" in
        --base) base="$2"; shift 2 ;;
        --keep-days) keep_days="$2"; shift 2 ;;
        --clean-build-dirs) clean_build_dirs=1; shift ;;
        *) echo "Unknown argument: $1" >&2; exit 2 ;;
    esac
done

if command -v cygpath > /dev/null; then
    base="$(cygpath -u "$base")"
fi
mkdir -p "$base"
base="$(cd "$base" && pwd)"

log() { echo "[prepare_vcpkg] $*" >&2; }

native_path() {
    if command -v cygpath > /dev/null; then cygpath -w "$1"; else echo "$1"; fi
}

commit="$(grep -o '"builtin-baseline"[^,}]*' "$repo/vcpkg.json" | grep -oE '[0-9a-f]{40}' || true)"
if [ -z "$commit" ]; then
    log "No builtin-baseline found in $repo/vcpkg.json"
    exit 1
fi

store="$base/vcpkg_git"
root="$base/vcpkg_${commit:0:8}"
downloads="$base/vcpkg_downloads"
stamp_name=".last-used"

if [ "$clean_build_dirs" = 1 ]; then
    log "Removing build folders from $root"
    rm -rf "$root/buildtrees" "$root/packages"
    exit 0
fi

# The shared clone keeps history back to the oldest commit the manifest needs (overrides
# point at port versions older than the baseline), same as clone_vcpkg_from_baseline.sh.
if [ ! -d "$store" ]; then
    oldest="$(grep '^VCPKG_OLDEST_COMMIT=' "$repo/build/clone_vcpkg_from_baseline.sh" | cut -d= -f2)"
    since=""
    if [ -n "$oldest" ]; then
        since="$(curl -s "https://api.github.com/repos/microsoft/vcpkg/commits/$oldest" | grep '"date"' | head -n 1 | awk -F '"' '{print $(NF-1)}')"
    fi
    rm -rf "$store.tmp"
    if [ -n "$since" ]; then
        log "Cloning vcpkg history since $since into $store"
        git clone --bare --shallow-since "$since" https://github.com/microsoft/vcpkg "$store.tmp" >&2
    else
        log "Cloning the full vcpkg history into $store"
        git clone --bare https://github.com/microsoft/vcpkg "$store.tmp" >&2
    fi
    mv "$store.tmp" "$store"
fi

if ! git -C "$store" cat-file -e "$commit^{commit}" 2> /dev/null; then
    log "Fetching vcpkg to get $commit"
    git -C "$store" fetch origin '+refs/heads/master:refs/heads/master' >&2
fi
if ! git -C "$store" cat-file -e "$commit^{commit}" 2> /dev/null; then
    git -C "$store" fetch origin "$commit" >&2
fi
git -C "$store" cat-file -e "$commit^{commit}"

if [ ! -d "$root" ]; then
    git -C "$store" worktree prune
    log "Creating $root at $commit"
    git -C "$store" worktree add --detach "$root" "$commit" >&2
elif [ "$(git -C "$root" rev-parse HEAD)" != "$commit" ]; then
    # Someone moved it. Put it back, and drop the tool so it is bootstrapped again.
    log "$root was not at $commit; checking it out again"
    git -C "$root" checkout --force --detach "$commit" >&2
    rm -f "$root/vcpkg" "$root/vcpkg.exe"
else
    log "Using $root at $commit"
fi
touch "$root/$stamp_name"
mkdir -p "$downloads"

# Only folders carrying the stamp were made by this script; anything else is left alone.
for dir in "$base"/vcpkg_*; do
    name="$(basename "$dir")"
    [[ "$name" =~ ^vcpkg_[0-9a-f]{8}$ ]] || continue
    [ "$dir" = "$root" ] && continue
    [ -f "$dir/$stamp_name" ] || continue
    if [ -n "$(find "$dir/$stamp_name" -mtime +"$keep_days")" ]; then
        log "Removing $dir, unused for more than $keep_days days"
        git -C "$store" worktree remove --force "$dir" >&2 || rm -rf "$dir"
    fi
done
git -C "$store" worktree prune

echo "VCPKG_ROOT=$(native_path "$root")"
echo "VCPKG_COMMIT=$commit"
echo "VCPKG_DOWNLOADS=$(native_path "$downloads")"
