#!/usr/bin/env bash
# Publishes the committed firmware as a GitHub release, where Crate finds it.
#   tools/release.sh "What changed"            build, test, check and publish
#   tools/release.sh --dry-run "What changed"  everything except publishing
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."

dry=
if [[ "${1:-}" == --dry-run ]]; then dry=1; shift; fi
notes=${1:?"Say what changed, in one line or more"}
stop() { echo "Not released: $*" >&2; exit 1; }
setting() { sed -n "s/^set($1 \"\([0-9.]*\)\".*/\1/p" CMakeLists.txt; }

repository=$(git remote get-url origin | sed -E 's#^(https://github.com/|git@github.com:)##; s#\.git$##')
version=$(setting ECHO_FIRMWARE_VERSION)
number=$(setting ECHO_NEO_IMAGE_NUMBER)
commit=$(git rev-parse HEAD)
branch=$(git branch --show-current)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ && $number =~ ^[0-9]{3}$ ]] || stop "no version in CMakeLists.txt"
[[ $repository != BasilSkyWalk/* ]] || stop "origin is the original project, not the fork"
[[ $branch == next ]] || stop "releases are made from next, not $branch"
[[ -z $(git status --porcelain) ]] || stop "there are uncommitted changes"
if [[ -z $dry ]]; then
    git fetch --quiet origin "$branch"
    [[ $(git rev-parse FETCH_HEAD) == "$commit" ]] || stop "push $branch first"
fi

released=$(gh release list -R "$repository" --limit 200 --json tagName --jq '.[].tagName')
if grep -qx "v$version" <<< "$released"; then stop "v$version is already released"; fi
highest=$(printf '%s\n' "$released" "v$version" | sort -V | tail -1)
[[ $highest == "v$version" ]] || stop "$highest is newer than v$version"
if [[ -n $released ]]; then
    last=$(gh release view -R "$repository" --json assets --jq '.assets[].name' | sed -n 's/^DP3_V\([0-9]*\)\.IMG$/\1/p')
    [[ -z $last || $number -gt $last ]] || stop "image number $number is not above $last"
fi

toolchain=../helpers/env.sh
if [[ -f $toolchain ]]; then . "$toolchain"; PATH=$(readlink -f ../helpers/venv/bin):$PATH; fi
image=build/neo/DP3_V$number.IMG
rm -f "$image"
versions=(-D "ECHO_FIRMWARE_VERSION=$version" -D "ECHO_NEO_IMAGE_NUMBER=$number")
cmake --preset neo "${versions[@]}" > /dev/null
cmake --preset neo-sim "${versions[@]}" > /dev/null
cmake --build --preset neo | tail -1
cmake --build --preset neo-sim | tail -1
ctest --preset neo-sim -j8 | tail -3

python3 - "$image" "$version" "$(git rev-parse --short HEAD)" <<'P'
import struct, sys
sys.path.insert(0, "engine/tools")
import make_image as made
path, version, commit = sys.argv[1:]
image = open(path, "rb").read()
high, patch = struct.unpack_from("<II", image, made.VERSION_OFFSET)
tag = image[made.BUILD_TAG_OFFSET:made.BUILD_TAG_OFFSET + made.TEXT_FIELD_SIZE].split(b"\0")[0].decode()
problems = made.validate_image(image)
if f"{high >> 24}.{high >> 16 & 255}.{patch}" != version:
    problems.append("the image has another version")
if tag != commit:
    problems.append(f"the image was built from {tag}, not {commit}")
if problems:
    sys.exit("Not released: " + "; ".join(problems))
P
sha256sum "$image"
if [[ -d ../images ]]; then cp "$image" ../images/; fi
if [[ -n $dry ]]; then echo "Ready: NeoDial $version, $(basename "$image"), to $repository"; exit; fi
gh release create "v$version" "$image" -R "$repository" --target "$commit" --latest \
    --title "NeoDial $version" --notes "$notes"
