cmake_minimum_required(VERSION 3.22)
project(blendertouch CXX)
add_library(blendertouch SHARED touch.cpp gles31.cpp volumes.cpp savepath.cpp slots.cpp threadpool.cpp
            surfaces.cpp session.cpp memory.cpp spill.cpp)
target_compile_features(blendertouch PRIVATE cxx_std_17)
target_compile_options(blendertouch PRIVATE -O2 -fno-math-errno -Wall -Wextra -Wno-invalid-offsetof -fno-exceptions -fno-rtti -fvisibility=hidden)
target_link_options(blendertouch PRIVATE -s -Wl,-z,max-page-size=16384)
target_link_libraries(blendertouch android log dl EGL GLESv3)
