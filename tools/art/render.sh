#!/bin/sh
# tools/art/render.sh [--fast] : every picture, three Blenders side by side. Logs in build/.
B="${BLENDER:-/c/Program Files/Blender Foundation/Blender 5.1/blender.exe}"; mkdir -p build/art
"$B" -b -P tools/art/art.py -- bird hero logo digits buttons panel medals $1 > build/r1.log 2>&1 &
"$B" -b -P tools/art/art.py -- pipes0 pipes1 pipes2 ground0 ground1 ground2 clouds0 clouds1 clouds2 $1 > build/r2.log 2>&1 &
"$B" -b -P tools/art/art.py -- hills0 hills1 hills2 far0 far1 far2 $1 > build/r3.log 2>&1 &
wait; grep -n -E "Error:|Traceback" build/r?.log; grep -h Saved build/r?.log | wc -l
