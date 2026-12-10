# syntax=docker/dockerfile:1.7
#
# Commit image for moveit (ROS 1 Noetic, catkin).
#
# STANDALONE form: moveit 1 targets ROS Noetic, whose packages (roscpp, moveit_msgs,
# geometric_shapes, srdfdom, urdf, fcl, ...) are published only for Ubuntu 20.04. The org base
# (Debian trixie) has no ROS 1, so this builds FROM the official ros:noetic-ros-base image pinned
# by digest and replicates the base contract here: the mayhem/agent/sandbox identities, /mayhem
# owned by mayhem, the CC/CXX/SANITIZER_FLAGS/LIB_FUZZING_ENGINE/STANDALONE_FUZZ_MAIN ENV, and a
# clang with version-matched libFuzzer/ASan/UBSan runtimes (clang-12, libclang-common-12-dev).
FROM ros:noetic-ros-base@sha256:72b8bc59035dc0a5b8e07aae28c16caa84192971d72d207c72ed734fb1d5e97d

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

ENV DEBIAN_FRONTEND=noninteractive

USER root
# moveit_core's build/test dependencies (what `rosdep install --from-paths moveit_core` resolves
# to), installed once here so build.sh never touches the network.
RUN apt-get update && apt-get install -yq --no-install-recommends \
      clang-12 libclang-common-12-dev llvm-12 \
      ros-noetic-geometric-shapes ros-noetic-srdfdom ros-noetic-moveit-msgs \
      ros-noetic-eigen-stl-containers ros-noetic-kdl-parser ros-noetic-urdf \
      ros-noetic-octomap ros-noetic-octomap-msgs ros-noetic-pybind11-catkin \
      ros-noetic-random-numbers ros-noetic-ruckig ros-noetic-tf2-eigen \
      ros-noetic-tf2-geometry-msgs ros-noetic-tf2-kdl ros-noetic-visualization-msgs \
      ros-noetic-trajectory-msgs ros-noetic-shape-msgs ros-noetic-sensor-msgs \
      ros-noetic-pluginlib ros-noetic-angles ros-noetic-rosunit ros-noetic-rostest \
      ros-noetic-moveit-resources-panda-moveit-config ros-noetic-moveit-resources-pr2-description \
      libbenchmark-dev libbullet-dev libassimp-dev liburdfdom-dev liboctomap-dev \
      libeigen3-dev liborocos-kdl-dev libgtest-dev google-mock git curl ca-certificates \
 && rm -rf /var/lib/apt/lists/* \
 && ln -sf /usr/bin/clang-12 /usr/local/bin/clang \
 && ln -sf /usr/bin/clang++-12 /usr/local/bin/clang++ \
 && ln -sf /usr/bin/llvm-symbolizer-12 /usr/local/bin/llvm-symbolizer

# LLVM's run-once standalone driver, pinned to the clang-matched release.
ADD https://raw.githubusercontent.com/llvm/llvm-project/llvmorg-12.0.0/compiler-rt/lib/fuzzer/standalone/StandaloneFuzzTargetMain.c \
    /opt/mayhem/StandaloneFuzzTargetMain.c
RUN chmod 0644 /opt/mayhem/StandaloneFuzzTargetMain.c

# The build contract (as the org base exports it) plus the ROS environment that
# /opt/ros/noetic/setup.bash would set, so harnesses run without sourcing anything.
ENV CC=clang CXX=clang++ \
    LIB_FUZZING_ENGINE=-fsanitize=fuzzer \
    STANDALONE_FUZZ_MAIN=/opt/mayhem/StandaloneFuzzTargetMain.c \
    SANITIZER_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g" \
    SRC=/mayhem \
    ROS_DISTRO=noetic \
    ROS_ROOT=/opt/ros/noetic/share/ros \
    ROS_PACKAGE_PATH=/opt/ros/noetic/share \
    ROS_ETC_DIR=/opt/ros/noetic/etc/ros \
    ROS_VERSION=1 \
    ROS_PYTHON_VERSION=3 \
    CMAKE_PREFIX_PATH=/opt/ros/noetic \
    PKG_CONFIG_PATH=/opt/ros/noetic/lib/pkgconfig \
    LD_LIBRARY_PATH=/opt/ros/noetic/lib:/opt/ros/noetic/lib/x86_64-linux-gnu \
    PYTHONPATH=/opt/ros/noetic/lib/python3/dist-packages \
    PATH=/opt/ros/noetic/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

# Identities (same UIDs as the org base).
RUN groupadd -g 10000 sandbox && useradd -u 10000 -g 10000 -M -s /usr/sbin/nologin sandbox \
 && groupadd -g 1000  agent   && useradd -u 1000  -g 1000  -m -s /bin/bash       agent \
 && groupadd -g 2000  mayhem  && useradd -u 2000  -g 2000  -m -s /bin/bash       mayhem \
 && mkdir -p /mayhem && chown -R 2000:2000 /mayhem

# ros images source setup.bash in their entrypoint; the ENV above already does that.
ENTRYPOINT []
CMD ["/bin/bash"]

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN bash mayhem/build.sh

RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
