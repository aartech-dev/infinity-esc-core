# ======================================================================
# CMake package configuration for Infinity-ESC Core
# ======================================================================
@PACKAGE_INIT@

include("${CMAKE_CURRENT_LIST_DIR}/InfinityEscCoreTargets.cmake")

set(InfinityEscCore_INCLUDE_DIRS "@PACKAGE_INCLUDE_INSTALL_DIR@")
set(InfinityEscCore_LIBRARIES InfinityEscCore)

message(STATUS "Found Infinity-ESC Core: ${InfinityEscCore_INCLUDE_DIRS}")
