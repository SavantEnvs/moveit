// Distance-field dumps (PropagationDistanceField::writeToStream output, read back with the
// istream constructor / readFromStream): a text header, then a zlib-compressed obstacle bitmap.
// The input is the whole file, read with readFromStream.
//
// The header's size_* / resolution set the voxel-grid allocation before any payload is read, so
// a 60-byte header can ask for terabytes. The harness reads the same header first and skips
// inputs whose grid would exceed kMaxCells; everything else goes to moveit's own reader.
#include "fuzz_common.h"

#include <cmath>
#include <sstream>

#include <moveit/distance_field/propagation_distance_field.h>

namespace {

constexpr double kMaxCellsPerAxis = 64;
constexpr double kMaxCells = 64.0 * 64.0 * 64.0;
constexpr double kMaxDistance = 0.5;

// The header keys readFromStream expects, in order.
const char* const kKeys[] = { "resolution:", "size_x:", "size_y:", "size_z:", "origin_x:", "origin_y:", "origin_z:" };

bool headerIsBounded(const std::string& text)
{
  std::istringstream is(text);
  double v[7];
  for (int i = 0; i < 7; ++i)
  {
    std::string key;
    is >> key;
    if (key != kKeys[i])
      return true;  // readFromStream stops before allocating
    is >> v[i];
    if (!is)
      v[i] = 0;  // a failed extraction leaves 0 in readFromStream's member too
  }
  const double res = v[0];
  if (!std::isfinite(res) || res < 0.01)
    return false;  // also bounds the sqrt table: (kMaxDistance / res)^2
  double cells = 1;
  for (int i = 1; i <= 3; ++i)
  {
    if (!std::isfinite(v[i]) || v[i] < 0 || v[i] / res > kMaxCellsPerAxis)
      return false;
    cells *= std::ceil(v[i] / res) + 1;
  }
  for (int i = 4; i <= 6; ++i)
    if (!std::isfinite(v[i]) || std::fabs(v[i]) > 1e6)
      return false;
  return cells <= kMaxCells;
}

}  // namespace

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
  fuzz::quietInit();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  std::string text(reinterpret_cast<const char*>(data), size);
  if (!headerIsBounded(text))
    return 0;
  try
  {
    std::istringstream is(text);
    // Not the istream constructor: it runs DistanceField(0, ..., resolution 0) first, and
    // distance_field.cpp:56 converts 1 / (2 * 0) to int (UB on every input). Reading into a field
    // built with valid parameters takes the same readFromStream path.
    distance_field::PropagationDistanceField df(0.1, 0.1, 0.1, 0.05, 0, 0, 0, kMaxDistance, (size & 1) != 0);
    if (df.readFromStream(is) && df.getXNumCells() > 0 && df.getYNumCells() > 0 && df.getZNumCells() > 0)
    {
      bool in_bounds;
      Eigen::Vector3d grad;
      df.getDistanceGradient(df.getOriginX(), df.getOriginY(), df.getOriginZ(), grad.x(), grad.y(), grad.z(),
                             in_bounds);
      df.getDistance(df.getXNumCells() / 2, df.getYNumCells() / 2, df.getZNumCells() / 2);
      std::ostringstream os;
      df.writeToStream(os);
    }
  }
  catch (const std::exception&)
  {
    // boost::iostreams' zlib_decompressor throws zlib_error on a corrupt payload.
  }
  return 0;
}
