import os
import socket
import threading
import sounddevice as sd
import numpy as np
from opuslib import Decoder
from queue import Queue
import struct
import time

LISTEN_IP = '0.0.0.0'
LISTEN_PORT = 2774
SAMPLERATE = 48000
CHANNELS = 2
CHUNK = 120
MAX_PACKET_SIZE = 5000
QUEUE_MAXSIZE = 10

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.bind((LISTEN_IP, LISTEN_PORT))

decoder = Decoder(SAMPLERATE, CHANNELS)
pcm_queue = Queue(maxsize=QUEUE_MAXSIZE)

addr = 0

def recv_thread():
    global addr
    while True:
        packet, addr = sock.recvfrom(MAX_PACKET_SIZE)
        if len(packet) < 8:
            continue  # 忽略过短数据

        # 前8字节是发送端时间戳
        timestamp_bytes = packet[:8]
        # audio_bytes = packet[8:]

        # 解析 Opus 音频
        # pcm_bytes = decoder.decode(audio_bytes, CHUNK * CHANNELS)
        # pcm = np.frombuffer(pcm_bytes, dtype=np.int16).reshape(-1, CHANNELS)
        # pcm = np.frombuffer(audio_bytes, dtype=np.int16).reshape(-1, CHANNELS)
        # 放入队列用于播放
        if pcm_queue.full():
            try:
                pcm_queue.get_nowait()
            except:
                pass
        # pcm_queue.put(audio_bytes)
        pcm_queue.put(packet)
        # 回发时间戳给发送端（只回8字节）
        sock.sendto(timestamp_bytes, addr)
        

threading.Thread(target=recv_thread, daemon=True).start()


audiotime = 0

def audio_callback(outdata, frames, time_, status):
    # global audiotime
    # counter = time.perf_counter()
    # print("audio dalta:", counter - audiotime)
    # audiotime = counter
    global addr
    try:
        audio_bytes = pcm_queue.get_nowait()
        timestamp = audio_bytes[:8]
        pcm = np.frombuffer(audio_bytes[8:], dtype=np.int16).reshape(-1, CHANNELS)
        sock.sendto(timestamp, addr) 
        if len(pcm) < frames:
            outdata[:len(pcm)] = pcm / 32768.0
            outdata[len(pcm):] = 0
            print("not enough frames")
        else:
            outdata[:] = pcm[:frames] / 32768.0
            
            
            
    except:
        outdata[:] = 0
       

with sd.OutputStream(samplerate=SAMPLERATE, channels=CHANNELS,
                     blocksize=CHUNK, dtype='float32',
                     callback=audio_callback,
                     latency=0.02):
    print("Receiving Opus audio + sending back timestamps... Press Ctrl+C to stop")
    try:
        while True:
            sd.sleep(1000)
    except KeyboardInterrupt:
        print("Stopped")