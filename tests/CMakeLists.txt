# 모듈별 독립 단위 테스트: AxiontelaTests<Module> 은 그 모듈 (과 의존 모듈) 만 링크한다 — 모듈 독립 사용 검증.
# 테스트 파일 → 모듈 매핑은 아래 표 하나. 새 테스트는 tests/unit/test_<주제>.cpp 를 만들고 표에 넣는다.

set(AXIONTELA_TESTS_Base        unit/test_error.cpp unit/test_handle.cpp unit/test_version.cpp)
set(AXIONTELA_TESTS_Diagnostics unit/test_assert.cpp unit/test_log.cpp unit/test_log_sink.cpp)
set(AXIONTELA_TESTS_Utility     unit/test_hash.cpp unit/test_sha256.cpp unit/test_crc32.cpp unit/test_semver.cpp unit/test_uuid.cpp)
set(AXIONTELA_TESTS_Text        unit/test_utf8.cpp unit/test_utf16.cpp unit/test_utf32.cpp unit/test_text_position.cpp unit/test_text_util.cpp)
set(AXIONTELA_TESTS_Time        unit/test_time.cpp unit/test_frame_pacer.cpp unit/test_deadline.cpp)
set(AXIONTELA_TESTS_Math        unit/test_math.cpp unit/test_math_v5.cpp)
set(AXIONTELA_TESTS_Random      unit/test_random.cpp unit/test_secure_random.cpp)
set(AXIONTELA_TESTS_Serialization unit/test_serialization.cpp unit/test_bitstream.cpp)
set(AXIONTELA_TESTS_Collections unit/test_small_vector.cpp unit/test_fixed_string.cpp unit/test_ring_buffer.cpp
    unit/test_sparse_set.cpp unit/test_collections_v2.cpp)
set(AXIONTELA_TESTS_IO          unit/test_file_io.cpp unit/test_memory_stream.cpp unit/test_buffered_stream.cpp)
set(AXIONTELA_TESTS_Platform    unit/test_platform.cpp)
set(AXIONTELA_TESTS_Memory      unit/test_memory.cpp unit/test_memory_v2.cpp)
set(AXIONTELA_TESTS_Threading   unit/test_threading.cpp unit/test_threading_v3.cpp)
set(AXIONTELA_TESTS_Event       unit/test_event.cpp)
set(AXIONTELA_TESTS_Profiling   unit/test_profiling.cpp)
set(AXIONTELA_TESTS_Task        unit/test_job_system.cpp unit/test_task_v3.cpp unit/test_executor_bridge.cpp)
set(AXIONTELA_TESTS_System      unit/test_system.cpp)
set(AXIONTELA_TESTS_Plugin      unit/test_plugin.cpp unit/test_plugin_registry.cpp)

add_library(axiontela_doctest_main STATIC main.cpp)
target_include_directories(axiontela_doctest_main SYSTEM PUBLIC third_party)
target_compile_definitions(axiontela_doctest_main PUBLIC DOCTEST_CONFIG_USE_STD_HEADERS)
target_compile_features(axiontela_doctest_main PUBLIC cxx_std_23)
target_compile_options(axiontela_doctest_main PUBLIC "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
target_link_libraries(axiontela_doctest_main PUBLIC axiontela_sanitizers)

foreach(module IN LISTS AXIONTELA_ENABLED_MODULES)
    if(NOT AXIONTELA_TESTS_${module})
        message(FATAL_ERROR "Axiontela: module ${module} has no unit tests (tests/CMakeLists.txt)")
    endif()
    set(exe AxiontelaTests${module})
    add_executable(${exe} ${AXIONTELA_TESTS_${module}})
    target_link_libraries(${exe} PRIVATE Axiontela::${module} axiontela_doctest_main axiontela_warnings)
    set_target_properties(${exe} PROPERTIES FOLDER "Axiontela/Tests")
    add_test(NAME ${module} COMMAND ${exe} --no-intro=true)
    set_tests_properties(${module} PROPERTIES LABELS "unit;${module}")
endforeach()

# 모듈 의존 검사 (include 방향) — cmake/AxiontelaModuleGraph.cmake 와 실제 #include 를 비교한다
add_test(NAME ModuleDependencies
    COMMAND ${CMAKE_COMMAND} -DAXIONTELA_ROOT=${PROJECT_SOURCE_DIR} -P ${PROJECT_SOURCE_DIR}/tools/check_module_deps.cmake)
set_tests_properties(ModuleDependencies PROPERTIES LABELS "lint")

# Plugin 테스트용 동적 라이브러리 (헤더만 쓴다 — Axiontela 정적 라이브러리를 링크하지 않는다)
if(TARGET AxiontelaTestsPlugin)
    add_library(axiontela_test_plugin MODULE plugin/test_plugin_module.cpp)
    target_include_directories(axiontela_test_plugin PRIVATE $<TARGET_PROPERTY:AxiontelaBase,INTERFACE_INCLUDE_DIRECTORIES>)
    target_compile_features(axiontela_test_plugin PRIVATE cxx_std_23)
    target_compile_options(axiontela_test_plugin PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
    target_link_libraries(axiontela_test_plugin PRIVATE axiontela_sanitizers)
    set_target_properties(axiontela_test_plugin PROPERTIES FOLDER "Axiontela/Tests" PREFIX "" OUTPUT_NAME "axiontela_test_plugin")
    add_dependencies(AxiontelaTestsPlugin axiontela_test_plugin)
    target_compile_definitions(AxiontelaTestsPlugin PRIVATE
        AXIONTELA_TEST_PLUGIN_PATH="$<TARGET_FILE:axiontela_test_plugin>")
endif()
