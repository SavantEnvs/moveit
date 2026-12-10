// Shared setup for the moveit_core harnesses: a small robot model built once from an embedded
// URDF + SRDF (no ROS master, no parameter server), quiet logging, and a bounded ROS message
// deserializer.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include <moveit/robot_model/robot_model.h>
#include <ros/console.h>
#include <ros/serialization.h>
#include <ros/time.h>
#include <srdfdom/model.h>
#include <urdf_parser/urdf_parser.h>

namespace fuzz {

// A 4-DOF arm (3 revolute + 1 prismatic) with collision geometry on every link, mounted on a
// floating virtual joint, plus a planar-jointed mobile link: covers single- and multi-DOF joints.
static const char* const kURDF = R"(<?xml version="1.0"?>
<robot name="fuzzbot">
  <link name="base_link"><collision><geometry><box size="0.4 0.4 0.1"/></geometry></collision></link>
  <link name="link1"><collision><origin xyz="0 0 0.25"/><geometry><cylinder radius="0.05" length="0.5"/></geometry></collision></link>
  <link name="link2"><collision><origin xyz="0 0 0.2"/><geometry><box size="0.08 0.08 0.4"/></geometry></collision></link>
  <link name="link3"><collision><origin xyz="0 0 0.15"/><geometry><sphere radius="0.06"/></geometry></collision></link>
  <link name="link4"><collision><geometry><box size="0.05 0.05 0.1"/></geometry></collision></link>
  <link name="tool"/>
  <link name="cart"><collision><geometry><box size="0.3 0.2 0.1"/></geometry></collision></link>
  <joint name="j1" type="revolute"><parent link="base_link"/><child link="link1"/><origin xyz="0 0 0.05"/>
    <axis xyz="0 0 1"/><limit lower="-3.14" upper="3.14" effort="10" velocity="2"/></joint>
  <joint name="j2" type="revolute"><parent link="link1"/><child link="link2"/><origin xyz="0 0 0.5"/>
    <axis xyz="0 1 0"/><limit lower="-1.57" upper="1.57" effort="10" velocity="2"/></joint>
  <joint name="j3" type="continuous"><parent link="link2"/><child link="link3"/><origin xyz="0 0 0.4"/>
    <axis xyz="0 1 0"/><limit effort="10" velocity="2"/></joint>
  <joint name="j4" type="prismatic"><parent link="link3"/><child link="link4"/><origin xyz="0 0 0.3"/>
    <axis xyz="0 0 1"/><limit lower="0" upper="0.2" effort="10" velocity="0.5"/></joint>
  <joint name="tool_joint" type="fixed"><parent link="link4"/><child link="tool"/><origin xyz="0 0 0.1"/></joint>
  <joint name="cart_joint" type="planar"><parent link="base_link"/><child link="cart"/><origin xyz="1 0 0"/>
    <axis xyz="0 0 1"/></joint>
</robot>)";

static const char* const kSRDF = R"(<?xml version="1.0"?>
<robot name="fuzzbot">
  <virtual_joint name="world_joint" type="floating" parent_frame="world" child_link="base_link"/>
  <group name="arm"><chain base_link="base_link" tip_link="tool"/></group>
  <group name="cart"><joint name="cart_joint"/></group>
  <group name="all"><group name="arm"/><group name="cart"/></group>
  <group_state name="home" group="arm"><joint name="j1" value="0"/><joint name="j2" value="0.3"/>
    <joint name="j3" value="0"/><joint name="j4" value="0.1"/></group_state>
  <disable_collisions link1="base_link" link2="link1" reason="Adjacent"/>
  <disable_collisions link1="link1" link2="link2" reason="Adjacent"/>
  <disable_collisions link1="link2" link2="link3" reason="Adjacent"/>
  <disable_collisions link1="link3" link2="link4" reason="Adjacent"/>
  <disable_collisions link1="base_link" link2="cart" reason="Adjacent"/>
</robot>)";

// Logging is set once here and never changed by an input.
inline void quietInit()
{
  ros::Time::init();
  ros::console::set_logger_level("ros", ros::console::levels::Fatal);
  ros::console::notifyLoggerLevelsChanged();
}

inline moveit::core::RobotModelPtr buildModel(const std::string& urdf_xml, const std::string& srdf_xml)
{
  urdf::ModelInterfaceSharedPtr urdf = urdf::parseURDF(urdf_xml);
  if (!urdf)
    return nullptr;
  auto srdf = std::make_shared<srdf::Model>();
  if (!srdf->initString(*urdf, srdf_xml))
    return nullptr;
  return std::make_shared<moveit::core::RobotModel>(urdf, srdf);
}

inline const moveit::core::RobotModelPtr& model()
{
  static moveit::core::RobotModelPtr m = buildModel(kURDF, kSRDF);
  return m;
}

// ROS's IStream resizes a vector to its 32-bit length prefix before reading any element, so a
// 12-byte input can request terabytes. Every element type in the moveit_msgs messages read here
// consumes at least one byte of the stream, so a length larger than the bytes left could never
// deserialize anyway (IStream would throw StreamOverrun on the first missing element): reject it
// up front with the same exception instead of allocating. Everything else is ROS's own
// deserializer, driven through this stream type.
class BoundedIStream : public ros::serialization::IStream
{
public:
  BoundedIStream(uint8_t* data, uint32_t count) : IStream(data, count)
  {
  }

  // IStream::advance moves the pointer first and compares after, which is pointer-overflow UB for
  // any length past the end; check before moving instead (same StreamOverrun contract).
  uint8_t* advance(uint32_t len)
  {
    if (len > getLength())
      ros::serialization::throwStreamOverrun();
    return IStream::advance(len);
  }

  template <typename T>
  void next(T& t)
  {
    ros::serialization::deserialize(*this, t);
  }

  template <typename T, typename A>
  void next(std::vector<T, A>& v)
  {
    uint32_t len;
    next(len);
    if (len > getLength())
      ros::serialization::throwStreamOverrun();
    v.resize(len);
    for (auto& e : v)
      next(e);
  }

  // vector<bool> has proxy elements; read each as a uint8 like ROS does.
  template <typename A>
  void next(std::vector<bool, A>& v)
  {
    uint32_t len;
    next(len);
    if (len > getLength())
      ros::serialization::throwStreamOverrun();
    v.resize(len);
    for (uint32_t i = 0; i < len; ++i)
    {
      uint8_t b;
      next(b);
      v[i] = b;
    }
  }
};

// Deserialize `msg` from the fuzz input; false when the bytes are not a complete message.
template <typename M>
bool deserialize(const uint8_t* data, size_t size, M& msg)
{
  if (size > UINT32_MAX)
    return false;
  std::vector<uint8_t> buf(data, data + size);
  BoundedIStream s(buf.empty() ? nullptr : buf.data(), static_cast<uint32_t>(buf.size()));
  try
  {
    s.next(msg);
  }
  catch (const ros::Exception&)
  {
    return false;
  }
  return true;
}

}  // namespace fuzz
