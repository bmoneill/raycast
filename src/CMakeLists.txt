set(LIBRARY_NAME "raycast")

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(LIBRARY_BASE_PATH "${CMAKE_CURRENT_SOURCE_DIR}")
set(LIBRARY_VERSION_HEADER "${CMAKE_CURRENT_BINARY_DIR}/raycast/raycast_version.h")

# Version
configure_file("${LIBRARY_BASE_PATH}/raycast/raycast_version.h.in" "${LIBRARY_VERSION_HEADER}" @ONLY)

set(LIBRARY_PUBLIC_SRC
 "${LIBRARY_BASE_PATH}/raycast/raycast.c"
)

set(LIBRARY_PUBLIC_HEADERS
 "${LIBRARY_BASE_PATH}/raycast/raycast.h"
 "${LIBRARY_VERSION_HEADER}"
)

add_library (
 ${LIBRARY_NAME} SHARED ${LIBRARY_PUBLIC_SRC}
)

add_library (
 ${LIBRARY_NAME}_static STATIC ${LIBRARY_PUBLIC_SRC}
)

foreach(target ${LIBRARY_NAME} ${LIBRARY_NAME}_static)
  # Same name as the installed target
  add_library(raycast::${target} ALIAS ${target})

  target_include_directories(
   ${target} PUBLIC
   "$<BUILD_INTERFACE:${LIBRARY_BASE_PATH}>"
   "$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/raycast>"
   "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
  )

  target_link_libraries(${target} PUBLIC SDL3::SDL3 PRIVATE m)

  set_target_properties(
   ${target} PROPERTIES
   PUBLIC_HEADER "${LIBRARY_PUBLIC_HEADERS}"
  )
endforeach()

set_target_properties(
 ${LIBRARY_NAME} PROPERTIES
 VERSION   ${PROJECT_VERSION}
 SOVERSION ${PROJECT_VERSION_MAJOR}
)

# Find the SDL3 that is installed in the same directory
if(RAYCAST_FETCHED_SDL3)
  if(APPLE)
    set_target_properties(${LIBRARY_NAME} PROPERTIES INSTALL_RPATH "@loader_path")
  else()
    set_target_properties(${LIBRARY_NAME} PROPERTIES INSTALL_RPATH "$ORIGIN")
  endif()
endif()

# Library installation directives
if(RAYCAST_INSTALL)
  set(LIBRARY_CMAKE_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/${LIBRARY_NAME}")

  install(
   TARGETS ${LIBRARY_NAME} ${LIBRARY_NAME}_static
   EXPORT raycastTargets
   RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
   LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
   ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
   PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/raycast
  )

  install(
   EXPORT raycastTargets
   NAMESPACE raycast::
   DESTINATION ${LIBRARY_CMAKE_DIR}
  )

  # Minor versions may change the API before 1.0
  write_basic_package_version_file(
   "${CMAKE_CURRENT_BINARY_DIR}/raycastConfigVersion.cmake"
   COMPATIBILITY SameMinorVersion
  )

  install(
   FILES raycastConfig.cmake "${CMAKE_CURRENT_BINARY_DIR}/raycastConfigVersion.cmake"
   DESTINATION ${LIBRARY_CMAKE_DIR}
  )
endif()
