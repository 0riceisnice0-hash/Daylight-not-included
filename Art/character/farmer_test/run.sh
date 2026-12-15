#!/bin/sh
# Proves that Astra's farmer can come into Unreal. Works only on copies and touches nothing else.
#   sh run.sh <scratch project folder> <copy of character_astra> <blender.exe> <UnrealEditor-Cmd.exe>
# Writes to <project>/Saved/FarmerTest and /Game/FarmerTest of the scratch project. Result: Saved/FarmerTest/result.json
[ $# -eq 4 ] || { sed -n 2,4p "$0"; exit 2; }
HERE=$(cd "$(dirname "$0")" && pwd -W 2>/dev/null || pwd); REAL=$(cd "$HERE/../../.." && pwd -W 2>/dev/null || pwd)
PROJECT=$(cd "$1" && pwd -W 2>/dev/null || pwd) || exit 2
SOURCE=$(cd "$2" && pwd -W 2>/dev/null || pwd) || exit 2
lower() { printf '%s' "$1" | tr 'A-Z' 'a-z'; }
# Both must lie outside the project this script belongs to.
for F in "$PROJECT" "$SOURCE"; do
	case "$(lower "$F")/" in "$(lower "$REAL")"/*) echo "Refused: $F is in the real project. Give me a copy."; exit 2;; esac
done
UPROJECT=$(ls "$PROJECT"/*.uproject | head -1); [ -f "$UPROJECT" ] || { echo "No .uproject in $PROJECT"; exit 2; }
OUT="$PROJECT/Saved/FarmerTest"; mkdir -p "$OUT"; rm -f "$OUT/result.json" "$OUT/prepared.json"
"$3" -b --factory-startup --python-exit-code 1 -P "$HERE/prepare.py" -- "$SOURCE" "$OUT" > "$OUT/prepare.log" 2>&1
[ -f "$OUT/prepared.json" ] || { echo "Blender step failed:"; tail -20 "$OUT/prepare.log"; exit 1; }
DNI_FARMER_PROJECT="$PROJECT" DNI_FARMER_SOURCE="$SOURCE" DNI_FARMER_OUT="$OUT" \
	"$4" "$UPROJECT" -run=pythonscript -script="$HERE/import_test.py" -AllowCommandletRendering -unattended -nosplash -stdout -FullStdOutLogOutput > "$OUT/import.log" 2>&1
[ -f "$OUT/result.json" ] || { echo "Unreal step wrote no result:"; grep -E "Error|Fatal" "$OUT/import.log" | tail -20; exit 1; }
cat "$OUT/result.json"; grep -q '"passed": true' "$OUT/result.json"
