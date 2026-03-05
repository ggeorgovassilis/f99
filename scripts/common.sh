#!/usr/bin/env bash
# Common configuration for F99 build scripts

# Compiler options
# -bt=dos: Build for DOS
# -0: Target 8086/8088 processor
# -zq: Quiet output
# -ml: Large memory model (Code > 64k, Data > 64k)
# -wx: Warning level max
# -s: no stack overflow checks
# -oa: relax alias checking (double pointers to global variables)
# -oe: expensive optimizations
# -oe=n : inline user functions depth
# -oh: repeated optimisations
# -oi+: maximum inline functions/max depth/intrinsics, libs
# -ok: enable register flow
# -ol+: loop unrolling
# -ot: optimize for speed
# -ox: maximum optimizations
# -oz: disable NPEs
# -zv: remove virtual functions
# -za: strict ANSI. Breaks inline assembly.
# -dDEBUG_LOGS: Enable logging
# -dNDEBUG: disable assertions

build=3

case "$build" in
    1) #benchmark
        export COMPILER_FLAGS="-dNDEBUG -bt=dos -0 -zq -ml -wx -oa -oe -oh -oi+ -ok -ol+ -zv -ot -ox -oz -s"
        ;;
    2) #development
        export COMPILER_FLAGS="-dDEBUG_LOGS -dDEBUG_LOG_GUARDS -bt=dos -0 -zq -ml -wx -ox -oa -oe -oh -oi+ -ok -ol+ -on -zv -ot"
        ;;
    3) #unused code
        export COMPILER_FLAGS="-bt=dos -dDEBUG_LOGS -dDEBUG_LOG_GUARDS -0 -zq -ml -wx"
        ;;
    *) #failure
        echo "Unknown build type: $build"
        exit 1
        ;;
esac


# Linker options
# -bt=dos: Build for DOS
# -0: Target 8086/8088 processor
# -zq: Quiet output
# -ml: Large memory model (Must match compiler!)
# -wx: Warning level max
# -k16384: Increase stack size to 6KB
export LINKER_FLAGS="-bt=dos -0 -zq -ml -wx -k6000 -oi -ol+ -ox -za -zv"
