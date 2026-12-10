// moveit_msgs/RobotTrajectory (ExecuteTrajectory action goals, DisplayTrajectory):
// RobotTrajectory::setRobotTrajectoryMsg, then the time parameterizations move_group runs on it.
#include "fuzz_common.h"

#include <moveit/robot_state/robot_state.h>
#include <moveit/robot_trajectory/robot_trajectory.h>
#include <moveit/trajectory_processing/iterative_spline_parameterization.h>
#include <moveit/trajectory_processing/iterative_time_parameterization.h>
#include <moveit/trajectory_processing/time_optimal_trajectory_generation.h>
#include <moveit_msgs/RobotTrajectory.h>

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
  fuzz::quietInit();
  fuzz::model();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  if (size < 1)
    return 0;
  const uint8_t mode = data[0];
  moveit_msgs::RobotTrajectory msg;
  if (!fuzz::deserialize(data + 1, size - 1, msg))
    return 0;
  const moveit::core::RobotModelPtr& m = fuzz::model();
  try
  {
    moveit::core::RobotState ref(m);
    ref.setToDefaultValues();
    robot_trajectory::RobotTrajectory traj(m, (mode & 1) ? "arm" : "all");
    traj.setRobotTrajectoryMsg(ref, msg);
    traj.unwind();
    traj.getDuration();
    switch ((mode >> 1) % 3)
    {
      case 0:
        trajectory_processing::IterativeParabolicTimeParameterization().computeTimeStamps(traj);
        break;
      case 1:
        trajectory_processing::IterativeSplineParameterization().computeTimeStamps(traj);
        break;
      default:
        trajectory_processing::TimeOptimalTrajectoryGeneration().computeTimeStamps(traj);
        break;
    }
    moveit_msgs::RobotTrajectory out;
    traj.getRobotTrajectoryMsg(out);
  }
  catch (const std::exception&)
  {
  }
  return 0;
}
