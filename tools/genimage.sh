#!/bin/sh
# genimage.sh <output.png> "<description>" [reference image]
# One image through OpenAI's Codex CLI, signed in as the user. Uses their ChatGPT allowance: keep it sparing.
[ $# -ge 2 ] || { echo "usage: genimage.sh <output.png> \"<description>\" [reference]"; exit 2; }
root="$(cd "$(dirname "$0")/.." && pwd)"
count="$root/Saved/genimage_count"; mkdir -p "$root/Saved"
used=$(cat "$count" 2>/dev/null || echo 0)
[ "$used" -lt "${GENIMAGE_LIMIT:-40}" ] || { echo "limit of ${GENIMAGE_LIMIT:-40} images reached; ask the lead"; exit 3; }
echo $((used + 1)) > "$count"
work="$(mktemp -d)"
set -- "$1" "$2" "$3"
[ -n "$3" ] && set -- "$1" "$2" "$3" -i "$(cygpath -w "$(realpath "$3")")"
dest="$1"; want="$2"; shift 3
# Codex only generates; this script collects the file, so Codex needs no write or command rights.
codex exec --ephemeral --ignore-user-config --skip-git-repo-check --color never -s read-only -C "$(cygpath -w "$work")" "$@" -- \
"Use your image generation tool to make exactly one image. Do not run any commands and do not try to save or copy the file. The image: $want" \
	< /dev/null > "$work/log.txt" 2>&1
session=$(grep -oE "session id: *[0-9a-f-]+" "$work/log.txt" | head -1 | awk '{print $3}')
made=$(ls -t "$HOME/.codex/generated_images/$session"/*.png 2>/dev/null | head -1)
[ -n "$session" ] && [ -s "$made" ] || { echo "no image; log: $work/log.txt"; tail -15 "$work/log.txt"; exit 1; }
mkdir -p "$(dirname "$dest")"; cp "$made" "$dest"; rm -rf "$work"; echo "saved $dest"
