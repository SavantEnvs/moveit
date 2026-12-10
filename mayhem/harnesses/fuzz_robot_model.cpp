// Robot description: URDF + SRDF strings (the robot_description / robot_description_semantic a
// node loads) -> moveit::core::RobotModel, then a RobotState over it. Input: URDF, a NUL byte,
// SRDF (no NUL: the whole input is the URDF and the SRDF is empty).
#include "fuzz_common.h"

#include <moveit/robot_state/robot_state.h>

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
  fuzz::quietInit();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  std::string in(reinterpret_cast<const char*>(data), size);
  size_t sep = in.find('\0');
  std::string urdf = in.substr(0, sep);
  std::string srdf = sep == std::string::npos ? "<robot name=\"x\"/>" : in.substr(sep + 1);
  try
  {
    moveit::core::RobotModelPtr m = fuzz::buildModel(urdf, srdf);
    if (!m)
      return 0;
    moveit::core::RobotState st(m);
    st.setToDefaultValues();
    st.update();
    for (const moveit::core::JointModelGroup* g : m->getJointModelGroups())
    {
      st.setToRandomPositions(g);
      st.enforceBounds(g);
      st.update();
    }
    st.updateCollisionBodyTransforms();
  }
  catch (const std::exception&)
  {
  }
  return 0;
}
