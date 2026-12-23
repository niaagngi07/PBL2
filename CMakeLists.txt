cmake_minimum_required(VERSION 3.10)
project(TrainDispatchSystem LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Đường dẫn thư viện MinGW UCRT64 (có thể ghi đè qua -DMINGW_PREFIX=...)
set(MINGW_PREFIX "C:/msys64/ucrt64" CACHE PATH "Prefix path containing Raylib include/lib")

set(SOURCES
    src/main.cpp
    src/Station.cpp
    src/Track.cpp
    src/SegmentTree.cpp
    src/Train.cpp
    src/Graph.cpp
    src/MapDatabase.cpp
    src/RenderUtils.cpp
    src/StationView.cpp
    src/TrackView.cpp
    src/TrainView.cpp
    src/UIPanel.cpp
    src/SimulationApp.cpp
)

add_executable(TrainDispatchSystem ${SOURCES})

target_include_directories(TrainDispatchSystem PRIVATE include)
if(EXISTS "${MINGW_PREFIX}/include")
    target_include_directories(TrainDispatchSystem PRIVATE "${MINGW_PREFIX}/include")
endif()
if(EXISTS "${MINGW_PREFIX}/lib")
    target_link_directories(TrainDispatchSystem PRIVATE "${MINGW_PREFIX}/lib")
endif()

# Liên kết Raylib và các thư viện phụ thuộc Windows
target_link_libraries(TrainDispatchSystem PRIVATE
    raylib
    opengl32
    gdi32
    winmm
)
