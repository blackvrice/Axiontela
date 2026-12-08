# 모듈 의존 검사: include/axiontela/<m> · src/<m> 의 #include <axiontela/<x>/...> 가 그래프 (cmake/AxiontelaModuleGraph.cmake) 에
# 적힌 직접 의존 (또는 자기 자신) 인지 본다. 공개 헤더가 운영체제 헤더 (windows.h 등) 를 include 하는지도 본다.
#   cmake -DAXIONTELA_ROOT=<저장소> -P tools/check_module_deps.cmake
# 위반이 있으면 FATAL_ERROR (종료 코드 1).

cmake_minimum_required(VERSION 3.28)

if(NOT AXIONTELA_ROOT)
    get_filename_component(AXIONTELA_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
endif()
include("${AXIONTELA_ROOT}/cmake/AxiontelaModuleGraph.cmake")

set(violations "")
set(known_dirs "")
foreach(module IN LISTS AXIONTELA_MODULES)
    string(TOLOWER "${module}" dir)
    list(APPEND known_dirs ${dir})
endforeach()

# 공개 헤더에 금지된 운영체제 · 그래픽 헤더
set(forbidden_public "windows[.]h|unistd[.]h|pthread[.]h|dlfcn[.]h|d3d12[.]h|vulkan|Metal|Cocoa|X11/")

foreach(module IN LISTS AXIONTELA_MODULES)
    string(TOLOWER "${module}" dir)
    set(allowed ${dir})
    foreach(dep IN LISTS AXIONTELA_MODULE_DEPS_${module})
        string(TOLOWER "${dep}" depdir)
        list(APPEND allowed ${depdir})
    endforeach()

    file(GLOB_RECURSE files
        "${AXIONTELA_ROOT}/include/axiontela/${dir}/*.hpp"
        "${AXIONTELA_ROOT}/src/${dir}/*.hpp"
        "${AXIONTELA_ROOT}/src/${dir}/*.cpp")
    foreach(file IN LISTS files)
        file(STRINGS "${file}" includes REGEX "^[ \t]*#[ \t]*include")
        file(RELATIVE_PATH rel "${AXIONTELA_ROOT}" "${file}")
        foreach(line IN LISTS includes)
            if(line MATCHES "<axiontela/([a-z]+)/")
                set(target_dir "${CMAKE_MATCH_1}")
                if(NOT target_dir IN_LIST known_dirs)
                    list(APPEND violations "${rel}: includes unknown module '${target_dir}'")
                elseif(NOT target_dir IN_LIST allowed)
                    list(APPEND violations "${rel}: module ${module} may not include '${target_dir}' (allowed: ${allowed})")
                endif()
            elseif(line MATCHES "\"(foundation|core|platform|network|render|editor)/")
                list(APPEND violations "${rel}: includes a Sandbox path: ${line}")
            endif()
            if(rel MATCHES "^include/" AND line MATCHES "[<\"](${forbidden_public})")
                list(APPEND violations "${rel}: public header includes an OS/graphics header: ${line}")
            endif()
        endforeach()
    endforeach()
endforeach()

# 모듈 디렉터리 중 그래프에 없는 것
file(GLOB public_dirs LIST_DIRECTORIES true "${AXIONTELA_ROOT}/include/axiontela/*")
foreach(path IN LISTS public_dirs)
    if(IS_DIRECTORY "${path}")
        get_filename_component(name "${path}" NAME)
        if(NOT name IN_LIST known_dirs)
            list(APPEND violations "include/axiontela/${name}: directory is not a module in cmake/AxiontelaModuleGraph.cmake")
        endif()
    endif()
endforeach()

if(violations)
    list(JOIN violations "\n  " text)
    message(FATAL_ERROR "Module dependency violations:\n  ${text}")
endif()
list(LENGTH AXIONTELA_MODULES count)
message(STATUS "Module dependencies OK (${count} modules)")
