#!/usr/bin/env bash
set -euo pipefail
[[ $# -eq 2 && -n "$2" ]] || { echo "name the commits to check: ci-commits.sh <before> <head>" >&2; exit 2; }
before="$1"
head="$2"
if [[ -n "$before" && ! "$before" =~ ^0+$ ]] && git cat-file -e "$before^{commit}" 2>/dev/null; then
	range="$before..$head"
else
	range="$head"
fi
exec bash "$(dirname "$0")/commits.sh" "$range"
