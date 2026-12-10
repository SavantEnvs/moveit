// moveit_msgs/PlanningScene as received by move_group on /planning_scene and the
// ApplyPlanningScene service: PlanningScene::usePlanningSceneMsg (collision objects, attached
// objects, octomaps, ACM, transforms, colors, robot state).
#include "fuzz_common.h"

#include <moveit/planning_scene/planning_scene.h>
#include <moveit_msgs/PlanningScene.h>

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
  fuzz::quietInit();
  fuzz::model();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  moveit_msgs::PlanningScene msg;
  if (!fuzz::deserialize(data, size, msg))
    return 0;
  planning_scene::PlanningScene ps(fuzz::model());
  try
  {
    ps.usePlanningSceneMsg(msg);
    ps.getCurrentStateNonConst().update();
    collision_detection::CollisionRequest req;
    req.contacts = true;
    req.max_contacts = 10;
    collision_detection::CollisionResult res;
    ps.checkCollision(req, res);
    moveit_msgs::PlanningScene out;
    ps.getPlanningSceneMsg(out);
  }
  catch (const std::exception&)
  {
    // geometric_shapes / octomap reject invalid parameters by throwing.
  }
  return 0;
}
