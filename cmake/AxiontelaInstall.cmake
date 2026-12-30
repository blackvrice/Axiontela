# 설치 · export. 빌드 트리와 설치 트리가 같은 타깃 이름 (Axiontela::<Module>, Axiontela::Core) 을 쓴다.

set(AXIONTELA_CMAKE_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/Axiontela")

get_property(_axiontela_targets GLOBAL PROPERTY AXIONTELA_BUILT_TARGETS)
if(TARGET AxiontelaC)
    list(APPEND _axiontela_targets AxiontelaC)
endif()
install(TARGETS ${_axiontela_targets} AxiontelaCore
    EXPORT AxiontelaTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT Development
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT Development
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT Development
    INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

# 공개 헤더: 켜진 모듈의 것만
foreach(_module IN LISTS AXIONTELA_ENABLED_MODULES)
    axiontela_module_dir(${_module} _dir)
    install(DIRECTORY "${PROJECT_SOURCE_DIR}/include/axiontela/${_dir}"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/axiontela" COMPONENT Development
        FILES_MATCHING PATTERN "*.hpp")
endforeach()
install(FILES "${AXIONTELA_GENERATED_INCLUDE_DIR}/axiontela/base/Version.hpp"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/axiontela/base" COMPONENT Development)
if(TARGET AxiontelaC)
    install(FILES "${PROJECT_SOURCE_DIR}/include/axiontela/axiontela_c.h"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/axiontela" COMPONENT Development)
endif()

# 디버그 심볼 (MSVC 정적 라이브러리의 컴파일 PDB) — 별도 컴포넌트 Symbols
if(MSVC)
    install(DIRECTORY "${PROJECT_BINARY_DIR}/pdb/$<CONFIG>/"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT Symbols
        FILES_MATCHING PATTERN "*.pdb")
endif()

install(EXPORT AxiontelaTargets
    NAMESPACE Axiontela::
    DESTINATION "${AXIONTELA_CMAKE_INSTALL_DIR}"
    COMPONENT Development)

set(AXIONTELA_INSTALLED_MODULES ${AXIONTELA_ENABLED_MODULES})
if(TARGET AxiontelaC)
    set(AXIONTELA_INSTALLED_C_ABI ON)
else()
    set(AXIONTELA_INSTALLED_C_ABI OFF)
endif()
configure_package_config_file(cmake/AxiontelaConfig.cmake.in
    "${PROJECT_BINARY_DIR}/AxiontelaConfig.cmake"
    INSTALL_DESTINATION "${AXIONTELA_CMAKE_INSTALL_DIR}")
# 1.0+: SameMajorVersion (SemVer 1.x ABI 동결). 0.x: SameMinorVersion.
if(PROJECT_VERSION_MAJOR GREATER_EQUAL 1)
    set(_axiontela_compat SameMajorVersion)
    set(_axiontela_abi_tag "${PROJECT_VERSION_MAJOR}")
else()
    set(_axiontela_compat SameMinorVersion)
    set(_axiontela_abi_tag "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
endif()
write_basic_package_version_file("${PROJECT_BINARY_DIR}/AxiontelaConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY ${_axiontela_compat})
install(FILES
    "${PROJECT_BINARY_DIR}/AxiontelaConfig.cmake"
    "${PROJECT_BINARY_DIR}/AxiontelaConfigVersion.cmake"
    DESTINATION "${AXIONTELA_CMAKE_INSTALL_DIR}"
    COMPONENT Development)

install(FILES LICENSE THIRD_PARTY_NOTICES.md DESTINATION "." COMPONENT Development)
install(FILES docs/API.md docs/QUICKSTART.md DESTINATION "docs" COMPONENT Development)

# tools/package.cmake 가 읽는 패키지 식별 정보
include(cmake/AxiontelaPlatformId.cmake)
axiontela_platform_id(_axiontela_platform)
string(REGEX MATCH "^[a-z]+" _axiontela_os "${_axiontela_platform}")
string(REGEX REPLACE "^[a-z]+-([a-z0-9_]+)-.*$" "\\1" _axiontela_arch "${_axiontela_platform}")
if(MSVC)
    set(_axiontela_is_msvc 1)
else()
    set(_axiontela_is_msvc "")
endif()
file(WRITE "${PROJECT_BINARY_DIR}/CMakeFiles/axiontela-package-info.txt"
"VERSION=${PROJECT_VERSION}
PLATFORM=${_axiontela_platform}
OS=${_axiontela_os}
ARCH=${_axiontela_arch}
COMPILER_ID=${CMAKE_CXX_COMPILER_ID}
COMPILER_VERSION=${CMAKE_CXX_COMPILER_VERSION}
ABI_TAG=${_axiontela_abi_tag}
GIT_COMMIT=${AXIONTELA_GIT_COMMIT}
MODULES=${AXIONTELA_ENABLED_MODULES}
HAS_C_ABI=${AXIONTELA_INSTALLED_C_ABI}
MSVC=${_axiontela_is_msvc}
")
