#!/bin/bash
# Traces the recorded run's parts, every stage played at random as both characters, and the overlay
# groups, JOBS at a time. trace_all.sh <game.cue> <input file> (after trace --keys into work/decomp/trace)
CUE=$1; IN=$2; T=work/decomp/trace; X=work/decomp/bin/trace.exe
AUTO_KEY=${AUTO_KEY:-$T/key_01.bin}; FRAMES=${FRAMES:-5000}; SEEDS=${SEEDS:-1}
{
    for k in $T/key_*.bin; do n=$(basename $k .bin | sed 's/key_//'); echo "run$n --input $IN --part $((10#$n))"; done
    for s in $SEEDS; do
        for st in 00 02 82 04 84 05 85 06 86 07 87 08 88 09 89 0A 8A 0B 0C 8C 0E 8E 10; do
            echo "a${s}r$st --auto $AUTO_KEY $st $s $FRAMES"
            echo "a${s}m$st --auto $AUTO_KEY $st $s $FRAMES maria"
        done
    done
    echo "groups --groups"
} | grep -E "${ONLY:-.}" | xargs -P "${JOBS:-14}" -L 1 sh -c 'cue=$0; x=$1; t=$2; d=$3; shift 3; mkdir -p $t/$d; "$x" "$cue" $t/$d "$@" > $t/$d/log.txt 2>&1 || echo "$d failed: $(tail -1 $t/$d/log.txt)"' "$CUE" $X $T
