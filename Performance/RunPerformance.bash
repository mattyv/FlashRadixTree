#!/usr/bin/env bash

#  RunPerformance.bash
#  FlashRadixTree
#
#  Created by Matthew Varendorff on 15/4/2024.
#


# Usage: [RUN_PREFIX="taskset -c 4"] ./RunPerformance.bash [binary]
# RUN_PREFIX is an optional command put in front of the binary, e.g. to pin it to one CPU.
# Run from the Performance folder.

# check arguments. Takes binary name but defaults to ../build/FlashRadixTree
if [ $# -eq 0 ]
then
    BINARY="../build/FlashRadixTreeWithSplay"
else
    BINARY=$1
fi

# check if binary exists
if [ ! -f "$BINARY" ]
then
    echo "Binary not found"
    exit 1
fi

# check if binary is executable
if [ ! -x "$BINARY" ]
then
    echo "Binary not executable"
    exit 1
fi

# check if binary is a file
if [ ! -f "$BINARY" ]
then
    echo "Binary not a file"
    exit 1
fi

SAMPLE_FILE="../sample_data.txt"

# On Linux the counters only work on one core type and the timings are only meaningful on one
# pinned core, so refuse to run unpinned.
if [ "$(uname)" = "Linux" ] && [ -z "$RUN_PREFIX" ]
then
    echo "RUN_PREFIX is not set. Pin the run to one core, for example:"
    echo "    RUN_PREFIX=\"taskset -c 2\" ./RunPerformance.bash ../build/FlashRadixTreeWithSplay"
    exit 1
fi

#clear benchmark folder contents
mkdir -p benchmarks
rm -f benchmarks/*

#run binary increasing multiplier by 50 earch time unitll 300
#format $BINARY -f $SAMPLE_FILE -m $i -t > benchmarks/multiplier_$i.txt
for ((i = 1; i <= 301; i += 50));
do
echo "Running $RUN_PREFIX $BINARY -f $SAMPLE_FILE -m $i -t > benchmarks/multiplier_$i.txt"

$RUN_PREFIX "$BINARY" -f $SAMPLE_FILE -m $i -t > benchmarks/multiplier_$i.txt || exit 1
done
