cmake_minimum_required(VERSION 3.28)
project(Axiontela VERSION 1.0.2 DESCRIPTION "Cross-platform C++23 foundation SDK" LANGUAGES C CXX)

# Axiontela — 독립 C++23 기반 라이브러리. docs/ARCHITECTURE.md
# 모듈 그래프: cmake/AxiontelaModuleGraph.cmake (단일 진실원)

set(AXIONTELA_IS_TOP_LEVEL ${PROJECT_IS_TOP_LEVEL})

option(AXIONTELA_BUILD_TESTS "Build Axiontela unit tests" ${AXIONTELA_IS_TOP_LEVEL})
option(AXIONTELA_BUILD_EXAMPLES "Build Axiontela examples" ${AXIONTELA_IS_TOP_LEVEL})
option(AXIONTELA_BUILD_BENCHMARKS "Build Axiontela benchmarks" OFF)
option(AXIONTELA_BUILD_C_SHARED "Build the C11 ABI shared library (axiontela_c, target Axiontela::C)" ON)
option(AXIONTELA_INSTALL "Generate Axiontela install rules" ON)
option(AXIONTELA_WARNINGS_AS_ERRORS "Treat warnings as errors" OFF)
option(AXIONTELA_ENABLE_SANITIZERS "Build with ASan + UBSan (GCC/Clang) or ASan (MSVC)" OFF)
option(AXIONTELA_ENABLE_TSAN "Build with ThreadSanitizer (GCC/Clang, not with ASan)" OFF)

# 정적 라이브러리가 기본이다 (배포 패키지). BUILD_SHARED_LIBS=ON 이면 모듈마다 동적 라이브러리를 만든다:
# - Windows: CMake 의 WINDOWS_EXPORT_ALL_SYMBOLS 로 함수 · 클래스를 내보낸다 (공개 헤더에 export 매크로가 없다).
#   공개 헤더에는 내보내야 하는 전역 데이터가 없다 — 새로 추가하지 않는다 (함수로 감싼다).
# - POSIX: 기본 가시성. 모든 코드는 PIC.
# - 실행 파일 · DLL 은 한 폴더 (bin/) 에 모아 테스트가 DLL 을 찾게 한다.
# 동적 라이브러리 바이너리 패키지 (manifest libraryType=shared) 는 [계획] — tools/package.cmake 는 정적만 만든다.
# 정적 라이브러리도 PIC 가 기본이다: 소비자가 자기 공유 라이브러리 (.so) 에 넣을 수 있어야 한다.
# 끄려면 -DCMAKE_POSITION_INDEPENDENT_CODE=OFF (정적 빌드에서만).
if(NOT DEFINED CMAKE_POSITION_INDEPENDENT_CODE)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()
if(BUILD_SHARED_LIBS)
    set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    if(NOT CMAKE_RUNTIME_OUTPUT_DIRECTORY)
        set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
    endif()
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(cmake/AxiontelaModuleGraph.cmake)
include(cmake/AxiontelaCompilerSettings.cmake)
include(cmake/AxiontelaModules.cmake)

find_package(Threads REQUIRED)

# --- 버전 헤더 (설치된다) -------------------------------------------------
set(AXIONTELA_GENERATED_INCLUDE_DIR "${PROJECT_BINARY_DIR}/generated/include")
if(NOT DEFINED AXIONTELA_GIT_COMMIT)
    find_package(Git QUIET)
    set(AXIONTELA_GIT_COMMIT "unknown")
    if(GIT_FOUND AND EXISTS "${PROJECT_SOURCE_DIR}/.git")
        execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
            OUTPUT_VARIABLE AXIONTELA_GIT_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(NOT AXIONTELA_GIT_COMMIT)
            set(AXIONTELA_GIT_COMMIT "unknown")
        endif()
    endif()
endif()
configure_file(cmake/Version.hpp.in "${AXIONTELA_GENERATED_INCLUDE_DIR}/axiontela/base/Version.hpp" @ONLY)

# --- 모듈 ------------------------------------------------------------------
axiontela_resolve_enabled_modules()
foreach(module IN LISTS AXIONTELA_MODULES)
    if(module IN_LIST AXIONTELA_ENABLED_MODULES)
        axiontela_add_module(${module})
    endif()
endforeach()

# Base 는 생성된 Version.hpp 와 스레드 라이브러리를 함께 준다
target_include_directories(AxiontelaBase PUBLIC "$<BUILD_INTERFACE:${AXIONTELA_GENERATED_INCLUDE_DIR}>")
foreach(threaded IN ITEMS Task Threading Profiling)
    if(TARGET Axiontela${threaded})
        target_link_libraries(Axiontela${threaded} PUBLIC Threads::Threads)
    endif()
endforeach()
if(TARGET AxiontelaPlugin AND NOT WIN32)
    target_link_libraries(AxiontelaPlugin PUBLIC ${CMAKE_DL_LIBS}) # dlopen
endif()
if(TARGET AxiontelaSystem AND WIN32)
    target_link_libraries(AxiontelaSystem PUBLIC advapi32) # RegGetValueA (ARM64 CPU 이름)
endif()
if(TARGET AxiontelaPlatform AND WIN32)
    target_link_libraries(AxiontelaPlatform PUBLIC shell32) # CommandLineToArgvW
endif()
if(TARGET AxiontelaRandom AND WIN32)
    target_link_libraries(AxiontelaRandom PUBLIC bcrypt) # BCryptGenRandom (SecureRandom)
endif()

# Axiontela::Core — 켜진 모든 모듈
add_library(AxiontelaCore INTERFACE)
add_library(Axiontela::Core ALIAS AxiontelaCore)
set_target_properties(AxiontelaCore PROPERTIES EXPORT_NAME Core)
foreach(module IN LISTS AXIONTELA_ENABLED_MODULES)
    target_link_libraries(AxiontelaCore INTERFACE Axiontela${module})
endforeach()

# Axiontela::C — 순수 C11 ABI 공유 라이브러리 (v0.6.0)
if(AXIONTELA_BUILD_C_SHARED AND TARGET AxiontelaBase AND TARGET AxiontelaDiagnostics AND TARGET AxiontelaUtility AND TARGET AxiontelaMemory)
    add_library(AxiontelaC SHARED src/ffi/AxiontelaC.cpp)
    add_library(Axiontela::C ALIAS AxiontelaC)
    set_target_properties(AxiontelaC PROPERTIES
        EXPORT_NAME C
        OUTPUT_NAME axiontela_c
        DEBUG_POSTFIX d
        POSITION_INDEPENDENT_CODE ON)
    target_compile_features(AxiontelaC PRIVATE cxx_std_23)
    target_compile_definitions(AxiontelaC PRIVATE AXIONTELA_C_BUILDING_DLL=1)
    target_include_directories(AxiontelaC PUBLIC
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
    target_link_libraries(AxiontelaC PRIVATE
        Axiontela::Base Axiontela::Diagnostics Axiontela::Utility Axiontela::Memory axiontela_warnings)
    if(MSVC)
        set_target_properties(AxiontelaC PROPERTIES
            COMPILE_PDB_NAME axiontela_c
            COMPILE_PDB_NAME_DEBUG axiontela_cd
            COMPILE_PDB_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/pdb/$<CONFIG>")
    endif()
endif()

message(STATUS "Axiontela ${PROJECT_VERSION}: modules = ${AXIONTELA_ENABLED_MODULES}")

# --- 테스트 · 예제 · 벤치마크 --------------------------------------------
if(AXIONTELA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
if(AXIONTELA_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
if(AXIONTELA_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()

# --- 설치 · 패키지 --------------------------------------------------------
if(AXIONTELA_INSTALL)
    include(cmake/AxiontelaInstall.cmake)
    include(packaging/AxiontelaCPack.cmake)
endif()
