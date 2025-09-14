cmake_minimum_required(VERSION 4.0)
project(receiver_cpp_win)

set(CMAKE_CXX_STANDARD 20)

set(OPUS_LIB "${CMAKE_SOURCE_DIR}/lib/opus/libopus.a")
set(RTAUDIO_LIB "${CMAKE_SOURCE_DIR}/lib/rtaudio/librtaudio.a")


set(CMAKE_EXE_LINKER_FLAGS -static)

add_executable(receiver_cpp_win main.cpp)

target_link_libraries(receiver_cpp_win
        PRIVATE
        ${OPUS_LIB}           # Opus 静态库
        ${RTAUDIO_LIB}        # RtAudio 静态库
        ws2_32
        ole32
        mfplat
        mf
        mfuuid
        strmiids
        winmm      # RtAudio可能依赖
        dsound     # RtAudio可能依赖
)