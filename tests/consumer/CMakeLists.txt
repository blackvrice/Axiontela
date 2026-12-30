# 설치된 (또는 압축을 푼) Axiontela 바이너리 패키지만으로 빌드되는 외부 소비자 프로젝트.
#   cmake -S tests/consumer -B <build> -DCMAKE_PREFIX_PATH=<패키지 루트>
# Axiontela 소스 트리를 참조하지 않는다.
cmake_minimum_required(VERSION 3.28)
project(AxiontelaConsumer LANGUAGES C CXX)

find_package(Axiontela 1.0 CONFIG REQUIRED COMPONENTS Base IO Task OPTIONAL_COMPONENTS C)
find_package(Axiontela 1.0 CONFIG REQUIRED COMPONENTS C)
if(NOT Axiontela_C_FOUND)
    message(FATAL_ERROR "Axiontela_C_FOUND must be TRUE when C component is present")
endif()

# 필요한 모듈만: IO 와 Task (Base · Diagnostics 는 자동으로 따라온다)
add_executable(consumer_modules modules.cpp)
target_link_libraries(consumer_modules PRIVATE Axiontela::IO Axiontela::Task)

# 전체
add_executable(consumer_core core.cpp)
target_link_libraries(consumer_core PRIVATE Axiontela::Core)

# 소비자의 공유 라이브러리 안에 정적 Axiontela 를 넣는다 — 패키지가 PIC 가 아니면 Linux 에서 링크가 실패한다
add_library(consumer_shared SHARED shared.cpp)
set_target_properties(consumer_shared PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
target_link_libraries(consumer_shared PRIVATE Axiontela::Core)
add_executable(consumer_shared_main shared_main.cpp)
target_link_libraries(consumer_shared_main PRIVATE consumer_shared)

# 순수 C11 소비자 (Axiontela::C 공유 라이브러리)
add_executable(consumer_c_abi c_abi.c)
set_target_properties(consumer_c_abi PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
target_compile_options(consumer_c_abi PRIVATE "$<$<C_COMPILER_ID:MSVC>:/utf-8>")
target_link_libraries(consumer_c_abi PRIVATE Axiontela::C)
if(WIN32)
    add_custom_command(TARGET consumer_c_abi POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_RUNTIME_DLLS:consumer_c_abi>"
            "$<TARGET_FILE_DIR:consumer_c_abi>"
        COMMAND_EXPAND_LISTS)
endif()

enable_testing()
add_test(NAME consumer_shared COMMAND consumer_shared_main)
add_test(NAME consumer_modules COMMAND consumer_modules)
add_test(NAME consumer_core COMMAND consumer_core)
add_test(NAME consumer_c_abi COMMAND consumer_c_abi)
