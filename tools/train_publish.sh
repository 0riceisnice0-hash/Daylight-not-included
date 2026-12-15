#!/bin/bash
# Background DLL publisher for the merge train. Copies the newest staged green DLL into the main project
# under the shared lock, then exits. Only one runs at a time; a newer stage is picked up before exit.
cd "$(dirname "$0")/.."
mkdir -p Saved/train
exec 9>Saved/train/publisher.pid
[ -f Saved/train/publisher.running ] && kill -0 "$(cat Saved/train/publisher.running)" 2>/dev/null && exit 0
echo $$ > Saved/train/publisher.running
. tools/lock.sh
while true; do
  STAGE=Saved/train/staged; [ -f "$STAGE/head.txt" ] || break
  want=$(cat "$STAGE/head.txt"); have=$(cat Saved/train/published_head.txt 2>/dev/null)
  [ "$want" = "$have" ] && break
  DNI_LOCK_PRIORITY=1 take_lock train-publish
  want=$(cat "$STAGE/head.txt"); ok=0
  for f in UnrealEditor-DNI.dll UnrealEditor-DNI.pdb UnrealEditor.modules; do
    [ -f "$STAGE/$f" ] || continue
    cp -f "$STAGE/$f" "Binaries/Win64/$f.new" && mv -f "Binaries/Win64/$f.new" "Binaries/Win64/$f" || ok=1
  done
  rm -rf Saved/.ue_lock; trap - EXIT INT TERM
  if [ $ok = 0 ]; then echo "$want" > Saved/train/published_head.txt
    echo "$(date +%H:%M:%S) PUBLISHED ${want:0:7} into the main project" >> Saved/train/history.txt
  else sleep 60; fi
done
rm -f Saved/train/publisher.running
