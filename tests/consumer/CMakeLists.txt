# 설치된 (또는 압축을 푼) Axiontela 바이너리 패키지만으로 빌드되는 외부 소비자 프로젝트.
#   cmake -S tests/consumer -B <build> -DCMAKE_PREFIX_PATH=<패키지 루트>
# Axiontela 소스 트리를 참조하지 않는다.
cmake_minimum_required(VERSION 3.28)
project(AxiontelaConsumer LANGUAGES CXX)

find_package(Axiontela 0.1 CONFIG REQUIRED COMPONENTS Base IO Task)

# 필요한 모듈만: IO 와 Task (Base · Diagnostics 는 자동으로 따라온다)
add_executable(consumer_modules modules.cpp)
target_link_libraries(consumer_modules PRIVATE Axiontela::IO Axiontela::Task)

# 전체
add_executable(consumer_core core.cpp)
target_link_libraries(consumer_core PRIVATE Axiontela::Core)

enable_testing()
add_test(NAME consumer_modules COMMAND consumer_modules)
add_test(NAME consumer_core COMMAND consumer_core)
