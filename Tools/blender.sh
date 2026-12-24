#!/bin/bash
# usage: blender.sh <script.py> [args]   headless Blender, two at a time on this machine, waits for 4 GB free
D=${UG_SCRATCH:-./_scratch}/ug_blender; mkdir -p "$D"; S=""
while [ -z "$S" ]; do for i in 1 2; do if mkdir "$D/$i" 2>/dev/null; then S="$D/$i"; echo $$ > "$S/pid"; break; else p=$(cat "$D/$i/pid" 2>/dev/null); if [ -n "$p" ] && ! kill -0 "$p" 2>/dev/null; then rm -f "$D/$i/pid"; rmdir "$D/$i"; fi; fi; done; [ -z "$S" ] && sleep 4; done
trap 'rm -f "$S/pid"; rmdir "$S"' EXIT
for k in $(seq 60); do if [ -f /proc/meminfo ]; then f=$(awk '/MemFree/{print int($2/1048576)}' /proc/meminfo); else f=$(sysctl -n hw.memsize 2>/dev/null | awk '{print int($1/1073741824)}'); fi; [ "$f" -ge 4 ] && break; sleep 10; done
"${BLENDER:-blender}" -b --factory-startup -t 6 -P "$1" -- "${@:2}"
