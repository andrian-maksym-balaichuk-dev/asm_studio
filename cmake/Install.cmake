include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(ASMSTUDIO_PACKAGE_CMAKE_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/asmstudio")

get_property(asmstudio_modules GLOBAL PROPERTY ASMSTUDIO_MODULE_TARGETS)
install(TARGETS asmstudio ${asmstudio_modules} EXPORT asmstudioTargets)
install(DIRECTORY "${PROJECT_SOURCE_DIR}/include/asmstudio" DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT asmstudioTargets NAMESPACE asmstudio:: DESTINATION ${ASMSTUDIO_PACKAGE_CMAKE_DIR})

write_basic_package_version_file(
    "${PROJECT_BINARY_DIR}/asmstudioConfigVersion.cmake"
    COMPATIBILITY SameMajorVersion
)
configure_package_config_file(
    "${PROJECT_SOURCE_DIR}/cmake/asmstudioConfig.cmake.in"
    "${PROJECT_BINARY_DIR}/asmstudioConfig.cmake"
    INSTALL_DESTINATION ${ASMSTUDIO_PACKAGE_CMAKE_DIR}
)
install(
    FILES
        "${PROJECT_BINARY_DIR}/asmstudioConfig.cmake"
        "${PROJECT_BINARY_DIR}/asmstudioConfigVersion.cmake"
    DESTINATION ${ASMSTUDIO_PACKAGE_CMAKE_DIR}
)
