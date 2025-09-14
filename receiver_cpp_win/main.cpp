#include <winsock2.h>
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>
#include <initguid.h>
#include "./lib/opus/opus.h"
#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <vector>
#include <iostream>
#include <ctime>

#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "Ole32.lib")

#define UDP_PORT 27742
#define SAMPLE_RATE 48000
#define CHANNELS 2
#define MAX_PACKET_SIZE 1500
#define PCM_FRAME_SIZE 960

std::queue<std::vector<short>> audioQueue;
std::mutex mtx;
std::condition_variable cv;
HANDLE sem = CreateSemaphore(NULL, 0, 10, NULL);

// -------------------- UDP 接收线程 --------------------
void udpReceiver(OpusDecoder* decoder) {
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);

    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(UDP_PORT);
    addr.sin_addr.s_addr = INADDR_ANY;
    bind(sock, (sockaddr*)&addr, sizeof(addr));

    char packet[MAX_PACKET_SIZE];
    std::vector<short> pcmBuffer(PCM_FRAME_SIZE * CHANNELS);

    std::cout << "UDP receiver started on port " << UDP_PORT << std::endl;

    while (true) {
        int recvLen = recv(sock, packet, MAX_PACKET_SIZE, 0);
        if (recvLen > 0) {

            int frameSize = opus_decode(decoder, (unsigned char*)packet, recvLen,
                                        pcmBuffer.data(), PCM_FRAME_SIZE, 0);

            if (frameSize > 0) {

                if (audioQueue.size()>=2) {
                    //queue full
                    std::cout<<"queue full, skip"<<std::endl;
                    continue;

                }
                std::vector<short> frame(pcmBuffer.begin(), pcmBuffer.begin() + frameSize * CHANNELS);
                {
                    std::lock_guard<std::mutex> lock(mtx);
                    audioQueue.push(frame);
                }

                // std::cout << audioQueue.size() << std::endl;
                ReleaseSemaphore(sem, 1, NULL);
            }
        }
    }
}

// -------------------- WASAPI 播放线程 --------------------
void wasapiPlay() {
    CoInitialize(nullptr);

    IMMDeviceEnumerator* pEnumerator = nullptr;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                     __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator);

    IMMDevice* pDevice = nullptr;
    pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &pDevice);

    IAudioClient* pAudioClient = nullptr;
    pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)&pAudioClient);

    WAVEFORMATEX wf{};
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = CHANNELS;
    wf.nSamplesPerSec = SAMPLE_RATE;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = CHANNELS * wf.wBitsPerSample / 8;
    wf.nAvgBytesPerSec = SAMPLE_RATE * wf.nBlockAlign;
    wf.cbSize = 0;

    pAudioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 400000, 0, &wf, nullptr);

    IAudioRenderClient* pRenderClient = nullptr;
    pAudioClient->GetService(__uuidof(IAudioRenderClient), (void**)&pRenderClient);

    pAudioClient->Start();

    UINT32 bufferFrameCount;
    pAudioClient->GetBufferSize(&bufferFrameCount);

    std::vector<short> silence(bufferFrameCount * CHANNELS, 0);

    while (true) {
        UINT32 numFramesPadding;
        pAudioClient->GetCurrentPadding(&numFramesPadding);
        UINT32 numFramesAvailable = bufferFrameCount - numFramesPadding;
        // std::cout<<"numFramesAvailable = "<<numFramesAvailable <<"\n padding is : "<< numFramesPadding
        // << "  max is : "<<bufferFrameCount<<std::endl;
        if (numFramesAvailable <=  PCM_FRAME_SIZE ) {
            Sleep(1);
            continue;
        }

        BYTE* pData = nullptr;
        pRenderClient->GetBuffer(PCM_FRAME_SIZE, &pData);

        std::vector<short> frame;
        if (0x00000102L != WaitForSingleObject(sem, 1000)) {
                // have data in 20ms
                std::unique_lock<std::mutex> lock(mtx);
                if (!audioQueue.empty()) {
                    frame = audioQueue.front();
                    audioQueue.pop();
                    //std::cout << size << std::endl;
                }
        }
        static int debug_count = 0;
        if (frame.empty()) {
            frame = silence;
            debug_count++;
            std::cout << "slience fame count : " << debug_count << std::endl;
            std::cout << "sender not start or network error " << std::endl;
        }
        size_t framesToCopy = PCM_FRAME_SIZE * CHANNELS;
        memcpy(pData, frame.data(), framesToCopy * sizeof(short));

        pRenderClient->ReleaseBuffer(PCM_FRAME_SIZE, 0);
    }

    pAudioClient->Stop();
    pRenderClient->Release();
    pAudioClient->Release();
    pDevice->Release();
    pEnumerator->Release();
    CoUninitialize();
}

// -------------------- 主函数 --------------------
int main() {
    int error;
    OpusDecoder* decoder = opus_decoder_create(SAMPLE_RATE, CHANNELS, &error);
    if (error != OPUS_OK) {
        std::cerr << "Failed to create Opus decoder\n";
        return -1;
    }

    std::thread receiverThread(udpReceiver, decoder);
    std::thread playerThread(wasapiPlay);

    receiverThread.join();
    playerThread.join();

    opus_decoder_destroy(decoder);
    return 0;
}
