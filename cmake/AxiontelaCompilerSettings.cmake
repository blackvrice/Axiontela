# 컴파일러 공통 설정. 경고 플래그는 빌드 트리 전용 (소비자에게 전파하지 않는다).

if(NOT CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 23)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# C++20 모듈을 쓰지 않는다 — 의존성 스캔 비용을 없앤다
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# Debug 와 Release 라이브러리를 한 패키지에 같이 담는다 (AxiontelaBased.lib · AxiontelaBase.lib)
set(CMAKE_DEBUG_POSTFIX d)

# Windows CRT: 기본은 동적 CRT (/MD · /MDd). 정적 CRT 패키지는 AXIONTELA_MSVC_STATIC_RUNTIME=ON 으로 따로 만든다.
option(AXIONTELA_MSVC_STATIC_RUNTIME "Use the static MSVC runtime (/MT)" OFF)
if(AXIONTELA_MSVC_STATIC_RUNTIME)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()

add_library(axiontela_warnings INTERFACE)
if(MSVC)
    target_compile_options(axiontela_warnings INTERFACE /W4 /permissive- /Zc:__cplusplus /Zc:preprocessor)
    if(AXIONTELA_WARNINGS_AS_ERRORS)
        target_compile_options(axiontela_warnings INTERFACE /WX)
    endif()
else()
    target_compile_options(axiontela_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
        -Wnon-virtual-dtor -Wold-style-cast -Woverloaded-virtual)
    if(AXIONTELA_WARNINGS_AS_ERRORS)
        target_compile_options(axiontela_warnings INTERFACE -Werror)
    endif()
endif()

# 새니타이저는 빌드 전체 속성이다 (MSVC ASan 은 모든 오브젝트가 같아야 링크된다) — 전역 옵션으로 건다.
# axiontela_sanitizers 는 호환용 빈 타깃.
add_library(axiontela_sanitizers INTERFACE)
if(AXIONTELA_ENABLE_SANITIZERS AND AXIONTELA_ENABLE_TSAN)
    message(FATAL_ERROR "Axiontela: ASan/UBSan and TSan cannot be combined")
endif()
if(AXIONTELA_ENABLE_SANITIZERS)
    if(MSVC)
        add_compile_options(/fsanitize=address)
    else()
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer
            -fno-sanitize-recover=undefined)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()
if(AXIONTELA_ENABLE_TSAN)
    if(MSVC)
        message(FATAL_ERROR "Axiontela: ThreadSanitizer is not available with MSVC")
    endif()
    add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
    add_link_options(-fsanitize=thread)
endif()
