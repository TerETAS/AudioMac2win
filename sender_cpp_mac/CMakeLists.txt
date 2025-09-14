cmake_minimum_required(VERSION 4.0)
project(sender_cpp_mac)

set(CMAKE_CXX_STANDARD 20)
set(OPUS_LIB "${CMAKE_SOURCE_DIR}/lib/opus/libopus.a")
set(RTAUDIO_LIB "${CMAKE_SOURCE_DIR}/lib/rtaudio/librtaudio.a")


add_executable(sender_cpp_mac main.cpp)
target_link_libraries(sender_cpp_mac
        PRIVATE
        ${OPUS_LIB}           # Opus 静态库
        ${RTAUDIO_LIB}        # RtAudio 静态库
        "-framework CoreAudio"
        "-framework AudioToolbox"
        "-framework CoreFoundation"
)