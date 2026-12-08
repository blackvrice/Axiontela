# CPack: 바이너리 SDK 아카이브. 이름 = Axiontela-<버전>-<os>-<arch>-<compiler>[-static-crt]
# manifest.json · checksums.sha256 은 tools/package.cmake 가 설치 트리 위에서 만든다 (CPack 대신 그 스크립트를 쓰는 것이 기본).

include(cmake/AxiontelaPlatformId.cmake)
axiontela_platform_id(AXIONTELA_PACKAGE_PLATFORM)

set(CPACK_PACKAGE_NAME "Axiontela")
set(CPACK_PACKAGE_VENDOR "blackvrice")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_FILE_NAME "Axiontela-${PROJECT_VERSION}-${AXIONTELA_PACKAGE_PLATFORM}")
set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/LICENSE")
set(CPACK_GENERATOR "ZIP;TGZ")
set(CPACK_ARCHIVE_COMPONENT_INSTALL ON)
set(CPACK_COMPONENTS_ALL Development Symbols)
set(CPACK_COMPONENTS_GROUPING IGNORE)
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)
include(CPack)
