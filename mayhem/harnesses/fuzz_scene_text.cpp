// .scene text format: PlanningScene::loadGeometryFromStream (what publish_scene_from_text and the
// RViz "Import scene" action feed a user-supplied file into).
#include "fuzz_common.h"

#include <moveit/planning_scene/planning_scene.h>
#include <sstream>

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
  fuzz::quietInit();
  fuzz::model();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  planning_scene::PlanningScene ps(fuzz::model());
  std::istringstream in(std::string(reinterpret_cast<const char*>(data), size));
  try
  {
    if (ps.loadGeometryFromStream(in))
    {
      moveit_msgs::PlanningScene out;
      ps.getPlanningSceneMsg(out);
      std::ostringstream os;
      ps.saveGeometryToStream(os);
      collision_detection::CollisionRequest req;
      collision_detection::CollisionResult res;
      ps.checkCollision(req, res);
    }
  }
  catch (const std::exception&)
  {
    // geometric_shapes rejects invalid shape parameters by throwing (e.g. negative box sizes).
  }
  return 0;
}
