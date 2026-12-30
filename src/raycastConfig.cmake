include(CMakeFindDependencyMacro)

# SDL3 may be installed next to raycast
find_dependency(SDL3 HINTS "${CMAKE_CURRENT_LIST_DIR}/..")

include("${CMAKE_CURRENT_LIST_DIR}/raycastTargets.cmake")
