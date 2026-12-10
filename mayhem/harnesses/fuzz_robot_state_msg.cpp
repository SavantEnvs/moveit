// moveit_msgs/RobotState (start states in every planning request, /attached_collision_object,
// the GetStateValidity service): robotStateMsgToRobotState and the round trip back.
#include "fuzz_common.h"

#include <moveit/robot_state/conversions.h>
#include <moveit/robot_state/robot_state.h>
#include <moveit_msgs/RobotState.h>

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
  fuzz::quietInit();
  fuzz::model();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  moveit_msgs::RobotState msg;
  if (!fuzz::deserialize(data, size, msg))
    return 0;
  moveit::core::RobotState st(fuzz::model());
  st.setToDefaultValues();
  try
  {
    if (moveit::core::robotStateMsgToRobotState(msg, st, true))
    {
      st.update();
      st.updateCollisionBodyTransforms();
      moveit_msgs::RobotState out;
      moveit::core::robotStateToRobotStateMsg(st, out, true);
    }
  }
  catch (const std::exception&)
  {
  }
  return 0;
}
