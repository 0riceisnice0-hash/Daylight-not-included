#!/bin/sh
# BUILDER: land staged Factory files atomically under the shared lock. Usage: sh land.sh "file1 file2 ..." "deleted1 ..."
# Copies staged files in, compiles while holding the lock, and puts the old files back if the build fails in Factory.
cd "$(dirname "$0")/../../.." || exit 1
. tools/lock.sh
take_lock "builder-land"
ST=docs/pending/builder_stage/Factory
BK=docs/pending/builder_stage/backup_$(date +%H%M%S)
mkdir -p $BK
for f in $1; do [ -f Source/DNI/Factory/$f ] && cp Source/DNI/Factory/$f $BK/; cp $ST/$f Source/DNI/Factory/$f; done
for f in $2; do [ -f Source/DNI/Factory/$f ] && mv Source/DNI/Factory/$f $BK/; done
echo "$1" > $BK/landed.txt
cmd //c "tools\\compile.bat" > Saved/compile.log 2>&1; r=$?
grep -E "error|Result" Saved/compile.log | sort -u | cut -c1-400 | head -60
if [ $r -ne 0 ]; then
  echo "BUILD FAILED: restoring"
  for f in $1; do rm -f Source/DNI/Factory/$f; [ -f $BK/$f ] && cp $BK/$f Source/DNI/Factory/$f; done
  for f in $2; do [ -f $BK/$f ] && mv $BK/$f Source/DNI/Factory/$f; done
fi
exit $r
