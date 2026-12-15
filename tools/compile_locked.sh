#!/bin/sh
# (lead, 15 Dec 20:50) Compiles no longer take the shared lock. The build train (tools/train.sh) compiles a separate copy of the
# project in D:/DNI_train and copies green DLLs into this project. This waits for a train compile of Source taken after you
# called it, then prints its errors and a Result line, as before. Full log: Saved/compile.log (your own copy: COMPILE_LOG=<file>).
# Red no longer blocks anybody: the main project keeps the last green DLL. Your own errors: Saved/train/red/<OWNER>.txt.
cd "$(dirname "$0")/.." || exit 1
bash tools/train_wait.sh; r=$?
[ -n "$COMPILE_LOG" ] && cp Saved/compile.log "$COMPILE_LOG" 2>/dev/null
exit $r
