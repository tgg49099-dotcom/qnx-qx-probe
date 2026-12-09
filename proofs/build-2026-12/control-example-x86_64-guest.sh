#!/bin/sh
toybox uname -a
manager &
pid=$!
waitfor /dev/qxprobe-official 5
echo "QX_WAITFOR_EXIT $?"
toybox ls -l /dev/qxprobe-official
echo "QX_LS_EXIT $?"
echo QX_READ_ONE_BYTE_BEGIN
toybox head -c 1 /dev/qxprobe-official
rc=$?
echo
echo "QX_READ_EXIT $rc"
kill "$pid"
echo QX_MATRIX_COMPLETE
