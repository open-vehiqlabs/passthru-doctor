#!/usr/bin/env bash
set -euo pipefail
[[ $# -eq 1 && -n "$1" ]] || { echo "name the commits to check: commits.sh <base>..<head>" >&2; exit 2; }
cd "$(dirname "$0")/.."
range="$1"
if [[ "$range" =~ ^0{40}\.\.(.+)$ ]]; then
	range="${BASH_REMATCH[1]}"
fi
log="$(git log --format='%h%x1f%H%x1f%B%x1e' "$range" 2>/dev/null)" || { echo "cannot read the commits of $range" >&2; exit 1; }
SKIP='\[(skip ci|ci skip|no ci|skip actions|actions skip)\]'
exempt=" "
failed=0
if [[ -f .commits-exempt ]]; then
	while IFS= read -r line || [[ -n "$line" ]]; do
		if [[ ! "$line" =~ ^[0-9a-f]{40}$ ]] || ! git cat-file -e "$line^{commit}" 2>/dev/null; then
			echo ".commits-exempt: '$line' is not the full name of a commit" >&2
			failed=1
			continue
		fi
		exempt+="$line "
	done <.commits-exempt
fi
shopt -s nocasematch
while IFS=$'\x1f' read -r -d $'\x1e' name full message; do
	name="${name##$'\n'}"
	while [[ "$message" == *$'\n' ]]; do
		message="${message%$'\n'}"
	done
	problems=()
	[[ -n "$message" ]] || problems+=("the message is empty")
	if [[ "$exempt" != *" $full "* ]]; then
		[[ "$message" != *$'\n'* ]] || problems+=("the message has more than one line")
		[[ -z "$message" || "$message" == *. ]] || problems+=("the message does not end in a period")
	elif [[ "$message" != *$'\n'* && "$message" == *. ]]; then
		problems+=("the message has the form, so .commits-exempt need not name it")
	fi
	[[ ! "$message" =~ $SKIP ]] || problems+=("the message has ${BASH_REMATCH[0]}, which keeps CI from running")
	for problem in "${problems[@]}"; do
		echo "$name: $problem" >&2
		failed=1
	done
done <<<"$log"
exit "$failed"
