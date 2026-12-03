#!/bin/sh
# Build the separate Linux test server; no Solaris package changes.
set -eu
[ "$#" -eq 1 ] || { echo "Usage: $0 PRIVATE_WORK_DIRECTORY" >&2; exit 2; }
recipe=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo=$(CDPATH= cd -- "$recipe/../../.." && pwd)
mkdir -p "$1"
work=$(CDPATH= cd -- "$1" && pwd)
case "$work/" in "$repo/"*) echo 'Use a scratch directory outside the source repository.' >&2; exit 2;; esac
commit=95ad3511d0410b9e132f140fabc4ca7afec433da
source_archive="$work/current-source.tar.gz"
pcre_archive="$work/pcre2-10.43.tar.gz"
[ -f "$source_archive" ] || curl -fL "https://codeload.github.com/pennmush/pennmush/tar.gz/$commit" -o "$source_archive"
[ -f "$pcre_archive" ] || curl -fL https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.43/pcre2-10.43.tar.gz -o "$pcre_archive"
python3 - "$source_archive" "$pcre_archive" <<'PY'
import hashlib,sys
for path,expected in zip(sys.argv[1:],['b45371f43bcd93b7dbdf8e76530b2860fa391613148c194dfdfc1459ec527b91','889d16be5abb8d05400b33c25e151638b8d4bac0e2d9c76e9d6923118ae8a34e']):
 with open(path,'rb') as f:actual=hashlib.sha256(f.read()).hexdigest()
 if actual!=expected:raise SystemExit('Source SHA256 mismatch: '+path)
PY
context=$(mktemp -d "$work/build.XXXXXX")
trap 'rm -rf "$context"' EXIT HUP INT TERM
tar xzf "$source_archive" -C "$context"
cp "$pcre_archive" "$context/pennmush-$commit/"
cp "$recipe/Dockerfile" "$context/"
docker --context "${MUSHCLIENT_DOCKER_CONTEXT:-orbstack}" build -t mushclient-pennmush:local "$context"
