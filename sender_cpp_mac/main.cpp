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

constexpr int SAMPLE_RATE = 48000;
constexpr int CHANNELS = 2;
constexpr int FRAME_SIZE = 960;  // 20ms @ 48kHz
constexpr int MAX_PACKET = 4000; // opus

// target address
const char *DEST_IP = "192.168.110.70"; // windows ip
constexpr int DEST_PORT = 27742;

std::atomic<bool> running(true);

// socket
int sockfd;
sockaddr_in destAddr;

// opus
OpusEncoder *encoder = nullptr;

// RtAudio callback
int audioCallback(void *outputBuffer, void *inputBuffer,
                  unsigned int nFrames,
                  double, RtAudioStreamStatus status, void *)
{
    if (status)
        std::cerr << "Stream overflow detected!" << std::endl;
    if (!inputBuffer)
        return 0;

    // input is short PCM
    short *in = static_cast<short *>(inputBuffer);

    // set opus
    unsigned char encoded[MAX_PACKET];
    int nbBytes = opus_encode(encoder, in, FRAME_SIZE, encoded, MAX_PACKET);
    if (nbBytes < 0)
    {
        std::cerr << "Opus encode failed: " << opus_strerror(nbBytes) << std::endl;
        return 0;
    }

    sendto(sockfd, encoded, nbBytes, 0, (sockaddr *)&destAddr, sizeof(destAddr));

    return 0;
}

int main()
{
    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0)
    {
        perror("socket");
        return 1;
    }
    memset(&destAddr, 0, sizeof(destAddr));
    destAddr.sin_family = AF_INET;
    destAddr.sin_port = htons(DEST_PORT);
    inet_pton(AF_INET, DEST_IP, &destAddr.sin_addr);

    // init Opus
    int err;
    encoder = opus_encoder_create(SAMPLE_RATE, CHANNELS, OPUS_APPLICATION_AUDIO, &err);
    if (err != OPUS_OK)
    {
        std::cerr << "Failed to create Opus encoder: " << opus_strerror(err) << std::endl;
        return 1;
    }
    opus_encoder_ctl(encoder, OPUS_SET_BITRATE(64000));

    // init  RtAudio
    RtAudio adc;
    if (adc.getDeviceCount() < 1)
    {
        std::cerr << "No audio devices found!" << std::endl;
        return 1;
    }

    RtAudio::StreamParameters params;
    params.deviceId = adc.getDefaultInputDevice();
    params.nChannels = CHANNELS;
    params.firstChannel = 0;

    unsigned int bufferFrames = FRAME_SIZE;
    try
    {
        adc.openStream(nullptr, &params, RTAUDIO_SINT16, SAMPLE_RATE, &bufferFrames, &audioCallback, nullptr);
        adc.startStream();
    }
    catch (RtAudioErrorType &e)
    {
        std::cout << e << std::endl;
        return 1;
    }

    std::cout << "Recording and sending via UDP... Press Enter to stop." << std::endl;
    std::cin.get();

    running = false;
    if (adc.isStreamRunning())
        adc.stopStream();
    if (adc.isStreamOpen())
        adc.closeStream();
    opus_encoder_destroy(encoder);
    close(sockfd);

    return 0;
}
