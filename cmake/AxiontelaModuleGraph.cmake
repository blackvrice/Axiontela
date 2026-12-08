# Axiontela 모듈 의존 그래프 — 단일 진실원.
#
# CMakeLists.txt (타깃 생성) 와 tools/check_module_deps.cmake (include 검사) 가 같이 읽는다.
# 규칙
#   - AXIONTELA_MODULES 는 위상 순서다: 모듈은 자기보다 앞에 있는 모듈에만 의존할 수 있다 (순환 금지).
#   - 의존은 직접 include 하는 모듈만 적는다. 다른 모듈의 헤더를 include 하려면 먼저 여기에 적는다.
#   - 모듈 이름은 PascalCase (타깃 Axiontela::<Name>), 디렉터리는 소문자 (include/axiontela/<name>, src/<name>).
#   - Base 는 아무것도 모른다. Axiontela 는 다른 자체 SDK (GraphicsSDK 등) 에 의존하지 않는다.

set(AXIONTELA_MODULES
    Base
    Diagnostics
    Utility
    Text
    Time
    Math
    Random
    Serialization
    Collections
    IO
    Platform
    Memory
    Threading
    Event
    Profiling
    Task
    System
    Plugin
)

set(AXIONTELA_MODULE_DEPS_Base "")
set(AXIONTELA_MODULE_DEPS_Diagnostics Base)
set(AXIONTELA_MODULE_DEPS_Utility Base)
set(AXIONTELA_MODULE_DEPS_Text Base)
set(AXIONTELA_MODULE_DEPS_Time Base)
set(AXIONTELA_MODULE_DEPS_Math Base)
set(AXIONTELA_MODULE_DEPS_Random Base)
set(AXIONTELA_MODULE_DEPS_Serialization Base)
set(AXIONTELA_MODULE_DEPS_Collections Base Diagnostics)
set(AXIONTELA_MODULE_DEPS_IO Base)
set(AXIONTELA_MODULE_DEPS_Platform Base Text)
set(AXIONTELA_MODULE_DEPS_Memory Base Diagnostics)
set(AXIONTELA_MODULE_DEPS_Threading Base Text)
set(AXIONTELA_MODULE_DEPS_Event Base)
set(AXIONTELA_MODULE_DEPS_Profiling Base)
set(AXIONTELA_MODULE_DEPS_Task Base Diagnostics)
set(AXIONTELA_MODULE_DEPS_System Base)
set(AXIONTELA_MODULE_DEPS_Plugin Base)

