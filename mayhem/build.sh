#!/usr/bin/env bash
#
# mayhem/build.sh — build moveit_core twice and the fuzz harnesses.
#
#   1. mayhem/build-fuzz: moveit_core with $SANITIZER_FLAGS + SanCov (-fsanitize=fuzzer-no-link) and
#      DWARF 3, then each mayhem/harnesses/fuzz_*.cpp linked as a libFuzzer binary and a -standalone
#      reproducer into mayhem/bin/.
#   2. mayhem/build-test: moveit_core with its normal (Release) flags and testing on, plus the
#      upstream gtest binaries that mayhem/test.sh runs.
#
# moveit_core is a catkin package; its dependencies are the ROS Noetic packages baked into the image,
# so it is configured directly with CMake (catkin's non-workspace mode, devel space inside the build
# dir). Everything resolves from /opt/ros/noetic: no network.
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

set +u
# shellcheck disable=SC1091
source /opt/ros/noetic/setup.bash
set -u

cd "$SRC"
M="$SRC/mayhem"

# SanCov only when sanitizers are on (an empty SANITIZER_FLAGS is the plain, un-instrumented build).
COV=""
[ -n "$SANITIZER_FLAGS" ] && COV="-fsanitize=fuzzer-no-link"

# ---- 1) sanitized moveit_core ------------------------------------------------------------------
# CMAKE_BUILD_TYPE=Fuzz has no per-config flags, so only ours apply (no -O3/-g that would override
# -gdwarf-3).
cmake -S "$SRC/moveit_core" -B "$M/build-fuzz" \
  -DCMAKE_BUILD_TYPE=Fuzz \
  -DCATKIN_ENABLE_TESTING=OFF \
  -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF \
  -DCMAKE_C_FLAGS="-O1 $SANITIZER_FLAGS $COV $DEBUG_FLAGS" \
  -DCMAKE_CXX_FLAGS="-O1 $SANITIZER_FLAGS $COV $DEBUG_FLAGS"
cmake --build "$M/build-fuzz" -j"$MAYHEM_JOBS"

FUZZLIB="$M/build-fuzz/devel/lib"
export PKG_CONFIG_PATH="$FUZZLIB/pkgconfig:${PKG_CONFIG_PATH:-}"
PC="$(pkg-config --cflags --libs moveit_core)"

# ---- 2) harnesses -------------------------------------------------------------------------------
mkdir -p "$M/bin" "$M/build-harness"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$M/lsan_off.cc" -o "$M/build-harness/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$M/build-harness/standalone_main.o"
for h in "$M"/harnesses/fuzz_*.cpp; do
  n="$(basename "$h" .cpp)"
  $CXX -std=c++14 -O1 $SANITIZER_FLAGS $COV $DEBUG_FLAGS -I"$M/harnesses" -c "$h" $PC -o "$M/build-harness/$n.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$M/build-harness/$n.o" "$M/build-harness/lsan_off.o" \
    $PC -Wl,-rpath,"$FUZZLIB":/opt/ros/noetic/lib:/opt/ros/noetic/lib/x86_64-linux-gnu -o "$M/bin/$n"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$M/build-harness/$n.o" "$M/build-harness/standalone_main.o" \
    "$M/build-harness/lsan_off.o" $PC -Wl,-rpath,"$FUZZLIB":/opt/ros/noetic/lib:/opt/ros/noetic/lib/x86_64-linux-gnu -o "$M/bin/$n-standalone"
done

# ---- 3) moveit_core's own unit tests, normal flags ----------------------------------------------
TESTS="test_world test_world_diff test_robot_model test_robot_state test_planning_scene test_transforms
       test_constraints test_orientation_constraints test_robot_trajectory test_time_parameterization
       test_collision_objects test_voxel_grid test_distance_field"
cmake -S "$SRC/moveit_core" -B "$M/build-test" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCATKIN_ENABLE_TESTING=ON \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
# shellcheck disable=SC2086
cmake --build "$M/build-test" -j"$MAYHEM_JOBS" --target $TESTS
