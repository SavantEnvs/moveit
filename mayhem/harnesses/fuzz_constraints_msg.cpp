// moveit_msgs/Constraints (goal and path constraints of every MotionPlanRequest):
// KinematicConstraintSet::add + decide against a robot state.
#include "fuzz_common.h"

#include <moveit/kinematic_constraints/kinematic_constraint.h>
#include <moveit/robot_state/robot_state.h>
#include <moveit/transforms/transforms.h>
#include <moveit_msgs/Constraints.h>

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
  fuzz::quietInit();
  fuzz::model();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  moveit_msgs::Constraints msg;
  if (!fuzz::deserialize(data, size, msg))
    return 0;
  const moveit::core::RobotModelPtr& m = fuzz::model();
  try
  {
    moveit::core::Transforms tf(m->getModelFrame());
    kinematic_constraints::KinematicConstraintSet ks(m);
    ks.add(msg, tf);
    moveit::core::RobotState st(m);
    st.setToDefaultValues();
    st.update();
    ks.decide(st, true);
    st.setVariablePosition("j2", 1.0);
    st.update();
    ks.decide(st, false);
    ks.getAllConstraints();
  }
  catch (const std::exception&)
  {
  }
  return 0;
}
