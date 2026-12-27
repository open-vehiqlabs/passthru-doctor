#!/usr/bin/env bash
set -euo pipefail
tools="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir "$work/tools"
cp "$tools/commits.sh" "$tools/ci-commits.sh" "$work/tools/"
cd "$work"
git init -q
commit() { git -c user.name=test -c user.email=test@example.invalid commit -q --allow-empty -m "$1"; git rev-parse HEAD; }
bad="$(commit "an unfinished message")"
good="$(commit "Add a finished message.")"
failed=0
expect() {
	local want="$1" before="$2" label="$3" head="${4:-$good}" got=0
	bash tools/ci-commits.sh "$before" "$head" >/dev/null 2>&1 || got=1
	if [[ "$got" == "$want" ]]; then echo "ok   $label"; else echo "FAIL $label"; failed=1; fi
}
expect 0 "$bad" "a known before checks only the new commits"
expect 1 "" "an empty before checks every commit reachable from the head"
expect 1 "0000000000000000000000000000000000000000" "a before of zeros checks every commit reachable from the head"
expect 1 "1234567890abcdef1234567890abcdef12345678" "a before that is not in the clone checks every commit reachable from the head"
late="$(commit "a late unfinished message")"
expect 1 "$good" "a known before fails when a new commit is bad" "$late"
git -c user.name=test -c user.email=test@example.invalid commit -q --amend --allow-empty -m "Replace the unfinished message." >/dev/null
first="$(git rev-list --max-parents=0 HEAD)"
git checkout -q --orphan rewritten
good="$(commit "Start again with one finished message.")"
expect 0 "$first" "a history replaced by a force push passes when the new commits are good"
expect 0 "" "a single root commit with a good message passes"
exit "$failed"
