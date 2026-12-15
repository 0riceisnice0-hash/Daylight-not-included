#!/bin/bash
# (lead, 15 Dec 20:50) The build train (tools/train.sh) replaced holding files back: it compiles in D:/DNI_train and only ever puts
# GREEN DLLs into this project, so this project always has a runnable build. Nothing in Source is swapped any more.
#   bash tools/green_build.sh                 wait for the train to compile the current Source and publish it if green
#   bash tools/green_build.sh <command ...>   then run the command under the shared lock (DNI_LOCK_HELD=1 for its own take_lock)
cd "$(dirname "$0")/.." || exit 1
DNI_WAIT_PUBLISH=1 bash tools/train_wait.sh | tail -3
. tools/lock.sh
take_lock green_build
export DNI_LOCK_HELD=1
trap 'rm -rf Saved/.ue_lock' EXIT INT TERM
. Saved/train/status.txt
echo "green_build $(date '+%F %T'): running on the train's last green DLL ($last_green_time)" > Saved/green_build.txt
[ $# -gt 0 ] && { echo "running: $*" | tee -a Saved/green_build.txt; "$@"; }
