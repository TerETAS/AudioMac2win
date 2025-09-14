#include <iostream>
#include <vector>
#include <thread>
#include <atomic>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include "./lib/rtaudio/RtAudio.h"
#include "./lib/opus/opus.h"

// 音频参数
constexpr int SAMPLE_RATE   = 48000;
constexpr int CHANNELS      = 2;
constexpr int FRAME_SIZE    = 960;   // 20ms @ 48kHz
constexpr int MAX_PACKET    = 4000;  // opus 最大压缩输出

// 目标地址
const char* DEST_IP = "192.168.110.70";  // 修改为 Windows 端 IP
constexpr int DEST_PORT = 27742;

std::atomic<bool> running(true);

// socket
int sockfd;
sockaddr_in destAddr;

// opus
OpusEncoder* encoder = nullptr;

// RtAudio 回调
int audioCallback(void* outputBuffer, void* inputBuffer,
                  unsigned int nFrames,
                  double /*streamTime*/, RtAudioStreamStatus status, void* /*userData*/) {
    if (status) std::cerr << "Stream overflow detected!" << std::endl;
    if (!inputBuffer) return 0;

    // 输入数据是 short PCM
    short* in = static_cast<short*>(inputBuffer);

    // opus 编码
    unsigned char encoded[MAX_PACKET];
    int nbBytes = opus_encode(encoder, in, FRAME_SIZE, encoded, MAX_PACKET);
    if (nbBytes < 0) {
        std::cerr << "Opus encode failed: " << opus_strerror(nbBytes) << std::endl;
        return 0;
    }

    // UDP 发送
    sendto(sockfd, encoded, nbBytes, 0, (sockaddr*)&destAddr, sizeof(destAddr));

    return 0;
}

int main() {
    // 初始化 socket
    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        perror("socket");
        return 1;
    }
    memset(&destAddr, 0, sizeof(destAddr));
    destAddr.sin_family = AF_INET;
    destAddr.sin_port = htons(DEST_PORT);
    inet_pton(AF_INET, DEST_IP, &destAddr.sin_addr);

    // 初始化 Opus
    int err;
    encoder = opus_encoder_create(SAMPLE_RATE, CHANNELS, OPUS_APPLICATION_AUDIO, &err);
    if (err != OPUS_OK) {
        std::cerr << "Failed to create Opus encoder: " << opus_strerror(err) << std::endl;
        return 1;
    }
    opus_encoder_ctl(encoder, OPUS_SET_BITRATE(64000));  // 比特率可调

    // 初始化 RtAudio
    RtAudio adc;
    if (adc.getDeviceCount() < 1) {
        std::cerr << "No audio devices found!" << std::endl;
        return 1;
    }

    RtAudio::StreamParameters params;
    params.deviceId = adc.getDefaultInputDevice();
    params.nChannels = CHANNELS;
    params.firstChannel = 0;

    unsigned int bufferFrames = FRAME_SIZE;
    try {
        adc.openStream(nullptr, &params, RTAUDIO_SINT16, SAMPLE_RATE, &bufferFrames, &audioCallback, nullptr);
        adc.startStream();
    } catch (RtAudioErrorType& e) {
        std::cout<< e << std::endl;
        return 1;
    }

    std::cout << "Recording and sending via UDP... Press Enter to stop." << std::endl;
    std::cin.get();

    running = false;
    if (adc.isStreamRunning()) adc.stopStream();
    if (adc.isStreamOpen()) adc.closeStream();
    opus_encoder_destroy(encoder);
    close(sockfd);

    return 0;
}
