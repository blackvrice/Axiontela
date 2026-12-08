# 마이크로 벤치마크 (Phase 2 기준선). Release 로 실행한다: axiontela_bench [반복 배수]
add_executable(axiontela_bench bench_main.cpp)
target_link_libraries(axiontela_bench PRIVATE Axiontela::Core axiontela_warnings)
set_target_properties(axiontela_bench PROPERTIES FOLDER "Axiontela/Benchmarks")
