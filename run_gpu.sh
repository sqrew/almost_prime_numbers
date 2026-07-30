#!/usr/bin/env bash
# run_gpu.sh -- build and run the WGPU APN searcher with optimizations

CARP_FORK_DIR="/home/sqrew/Desktop/Carp-fork"
PROJECT_DIR="/home/sqrew/Desktop/almost_prime_numbers"

if [ ! -d "$CARP_FORK_DIR" ]; then
    echo "Error: Carp-fork directory not found at $CARP_FORK_DIR"
    exit 1
fi

echo "Compiling WGPU APN searcher with optimizations..."
cd "$CARP_FORK_DIR"
CARP_DIR="$CARP_FORK_DIR" ./scripts/carp.sh --optimize -b $PROJECT_DIR/gpu_search.carp
mv out/Untitled $PROJECT_DIR/gpu_search_opt
cd $PROJECT_DIR
./gpu_search_opt "$@"
