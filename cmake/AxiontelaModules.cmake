# 모듈 타깃 생성. 그래프는 cmake/AxiontelaModuleGraph.cmake.
#
#   모듈 <Name> → 타깃 Axiontela<Name> (별칭 · export 이름 Axiontela::<Name>), 라이브러리 파일 Axiontela<Name>[d].lib/.a
#   헤더  include/axiontela/<name>/*.hpp         (공개 · 설치)
#   소스  src/<name>/*.cpp                       (모든 플랫폼)
#         src/<name>/windows|posix|linux|macos/*.cpp  (해당 플랫폼만)
#   소스가 없으면 INTERFACE (헤더 전용) 라이브러리다.
#
# 옵션 AXIONTELA_MODULE_<NAME> (대문자) 로 모듈을 끈다. 켜진 모듈이 의존하는 모듈은 자동으로 켜진다.

foreach(_module IN LISTS AXIONTELA_MODULES)
    string(TOUPPER "${_module}" _upper)
    option(AXIONTELA_MODULE_${_upper} "Build the Axiontela ${_module} module" ON)
endforeach()

# AXIONTELA_ENABLED_MODULES = 켜진 모듈 + 그 의존 (위상 순서)
function(axiontela_resolve_enabled_modules)
    set(required "")
    foreach(module IN LISTS AXIONTELA_MODULES)
        string(TOUPPER "${module}" upper)
        if(AXIONTELA_MODULE_${upper})
            list(APPEND required ${module})
        endif()
    endforeach()
    # 뒤에서 앞으로: 의존은 항상 앞에 있으므로 한 번 훑으면 닫힌다
    set(reversed ${AXIONTELA_MODULES})
    list(REVERSE reversed)
    foreach(module IN LISTS reversed)
        if(module IN_LIST required)
            foreach(dep IN LISTS AXIONTELA_MODULE_DEPS_${module})
                if(NOT dep IN_LIST required)
                    message(STATUS "Axiontela: enabling ${dep} (required by ${module})")
                    list(APPEND required ${dep})
                endif()
            endforeach()
        endif()
    endforeach()
    set(enabled "")
    foreach(module IN LISTS AXIONTELA_MODULES)
        if(module IN_LIST required)
            list(APPEND enabled ${module})
        endif()
    endforeach()
    set(AXIONTELA_ENABLED_MODULES ${enabled} PARENT_SCOPE)
endfunction()

function(axiontela_module_dir module out)
    string(TOLOWER "${module}" lower)
    set(${out} ${lower} PARENT_SCOPE)
endfunction()

function(axiontela_add_module module)
    axiontela_module_dir(${module} dir)
    set(target Axiontela${module})

    # 그래프 검사: 의존은 이미 만들어진 (앞선) 모듈이어야 한다 — 순환이 생길 수 없다
    foreach(dep IN LISTS AXIONTELA_MODULE_DEPS_${module})
        if(NOT TARGET Axiontela${dep})
            message(FATAL_ERROR "Axiontela: module ${module} depends on ${dep}, which is not defined before it "
                "(cmake/AxiontelaModuleGraph.cmake must be topologically ordered)")
        endif()
    endforeach()

    file(GLOB headers CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/include/axiontela/${dir}/*.hpp")
    file(GLOB sources CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/${dir}/*.cpp" "${PROJECT_SOURCE_DIR}/src/${dir}/*.hpp")
    set(platform_dirs "")
    if(WIN32)
        list(APPEND platform_dirs windows)
    else()
        list(APPEND platform_dirs posix)
        if(APPLE)
            list(APPEND platform_dirs macos)
        elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            list(APPEND platform_dirs linux)
        endif()
    endif()
    foreach(pdir IN LISTS platform_dirs)
        file(GLOB psources CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/${dir}/${pdir}/*.cpp"
            "${PROJECT_SOURCE_DIR}/src/${dir}/${pdir}/*.hpp")
        list(APPEND sources ${psources})
    endforeach()

    list(FILTER sources INCLUDE REGEX "\\.cpp$")
    if(sources)
        add_library(${target} ${sources} ${headers}) # STATIC, 또는 BUILD_SHARED_LIBS=ON 이면 SHARED
        set(scope PUBLIC)
        target_link_libraries(${target} PRIVATE $<BUILD_INTERFACE:axiontela_warnings> $<BUILD_INTERFACE:axiontela_sanitizers>)
        target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/src")
        # 정적 라이브러리의 디버그 정보: 컴파일 PDB 를 라이브러리 옆에 둔다 (심볼 패키지)
        if(MSVC)
            # Release 도 디버그 정보를 만든다 (심볼 패키지용 — 코드 생성에는 영향 없음)
            target_compile_options(${target} PRIVATE "$<$<CONFIG:Release>:/Zi>")
            set_target_properties(${target} PROPERTIES
                COMPILE_PDB_NAME ${target}
                COMPILE_PDB_NAME_DEBUG ${target}d
                COMPILE_PDB_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/pdb/$<CONFIG>")
        endif()
    else()
        add_library(${target} INTERFACE ${headers})
        set(scope INTERFACE)
    endif()
    add_library(Axiontela::${module} ALIAS ${target})
    set_target_properties(${target} PROPERTIES EXPORT_NAME ${module} FOLDER "Axiontela")
    target_compile_features(${target} ${scope} cxx_std_23)
    target_include_directories(${target} ${scope}
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
    # 공개 헤더는 UTF-8 이다 (주석 한국어). MSVC 가 시스템 코드 페이지로 읽지 않게 소비자에게도 전파한다.
    target_compile_options(${target} ${scope} "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
    foreach(dep IN LISTS AXIONTELA_MODULE_DEPS_${module})
        target_link_libraries(${target} ${scope} Axiontela${dep})
    endforeach()

    set_property(GLOBAL APPEND PROPERTY AXIONTELA_BUILT_TARGETS ${target})
endfunction()
