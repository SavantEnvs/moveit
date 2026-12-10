#!/usr/bin/env bash
#
# mayhem/test.sh — run moveit_core's own gtest suites (built by build.sh with normal Release flags
# into mayhem/build-test) and report CTRF counts. Each gtest asserts concrete values (joint
# positions, transforms, collision results, constraint verdicts), so a neutered binary fails.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SRC:=/mayhem}"
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

set +u
# shellcheck disable=SC1091
source /opt/ros/noetic/setup.bash
set -u

BIN="$SRC/mayhem/build-test/devel/lib/moveit_core"
TESTS="test_world test_world_diff test_robot_model test_robot_state test_planning_scene test_transforms
       test_constraints test_orientation_constraints test_robot_trajectory test_time_parameterization
       test_collision_objects test_voxel_grid test_distance_field"
# A suite that runs nothing, does not finish, or exits non-zero without a reported failure counts
# as one failure, so a binary that exits early cannot pass.
passed=0 failed=0 skipped=0
log="$(mktemp)"
for t in $TESTS; do
  if [ ! -x "$BIN/$t" ]; then
    echo "MISSING test binary $BIN/$t (run mayhem/build.sh first)" >&2
    failed=$((failed + 1)); continue
  fi
  args=()
  # CollisionDetectorTests load the FCL/Bullet detectors through pluginlib, which needs moveit_core
  # installed as a ROS package; the build tree is not one, so run only the PlanningScene cases.
  [ "$t" = test_planning_scene ] && args=(--gtest_filter='PlanningScene.*')
  "$BIN/$t" "${args[@]}" > "$log" 2>&1
  rc=$?
  ran=$(grep -cE '^\[ RUN      \]' "$log")
  ok=$(grep -cE '^\[       OK \]' "$log")
  bad=$(grep -cE '^\[  FAILED  \] [A-Za-z_0-9/]+\.[A-Za-z_0-9/]+ \(' "$log")
  sk=$(grep -cE '^\[  SKIPPED \] [A-Za-z_0-9/]+\.' "$log")
  done_line=$(grep -cE '^\[==========\] [0-9]+ tests? from .* ran' "$log")
  # a suite that ran nothing, did not finish, or exited non-zero without a reported failure
  if [ "$ran" -eq 0 ] || [ "$done_line" -eq 0 ] || { [ "$rc" -ne 0 ] && [ "$bad" -eq 0 ]; }; then
    echo "SUITE $t: abnormal (rc=$rc ran=$ran)"; tail -5 "$log"; bad=$((bad + 1))
  fi
  echo "SUITE $t: ran=$ran ok=$ok failed=$bad skipped=$sk rc=$rc"
  passed=$((passed + ok)); failed=$((failed + bad)); skipped=$((skipped + sk))
done
rm -f "$log"
emit_ctrf "gtest" "$passed" "$failed" "$skipped"
