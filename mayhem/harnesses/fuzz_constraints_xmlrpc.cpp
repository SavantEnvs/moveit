// Constraints from the parameter server / YAML config (XmlRpc value):
// kinematic_constraints::constructConstraints. Input: an XML-RPC <value> document.
#include "fuzz_common.h"

#include <moveit/kinematic_constraints/utils.h>
#include <xmlrpcpp/XmlRpcException.h>
#include <xmlrpcpp/XmlRpcValue.h>

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
  fuzz::quietInit();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  std::string xml(reinterpret_cast<const char*>(data), size);
  XmlRpc::XmlRpcValue v;
  int offset = 0;
  if (!v.fromXml(xml, &offset))
    return 0;
  moveit_msgs::Constraints c;
  try
  {
    kinematic_constraints::constructConstraints(v, c);
  }
  catch (const XmlRpc::XmlRpcException&)
  {
  }
  catch (const std::exception&)
  {
  }
  return 0;
}
