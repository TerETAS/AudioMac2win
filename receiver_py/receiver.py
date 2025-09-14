# receiver_opus_win_queue.py
import os
import socket
import threading
import sounddevice as sd
import numpy as np
import ctypes
import opuslib
from opuslib import Decoder
from queue import Queue


LISTEN_IP = '0.0.0.0'
LISTEN_PORT = 2774
SAMPLERATE = 48000
CHANNELS = 2
CHUNK = 480        
MAX_PACKET_SIZE = 1500
QUEUE_MAXSIZE = 10

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.bind((LISTEN_IP, LISTEN_PORT))


decoder = Decoder(SAMPLERATE, CHANNELS)

pcm_queue = Queue(maxsize=QUEUE_MAXSIZE)

def recv_thread():
    while True:
        
            packet, _ = sock.recvfrom(MAX_PACKET_SIZE)
            pcm_bytes = decoder.decode(packet, CHUNK * CHANNELS)
            pcm = np.frombuffer(pcm_bytes, dtype=np.int16).reshape(-1, CHANNELS)
            
            if pcm_queue.full():
                try:
                    pcm_queue.get_nowait()  
                except:
                    pass
            pcm_queue.put(pcm)
        

threading.Thread(target=recv_thread, daemon=True).start()

def audio_callback(outdata, frames, time, status):
    try:
        pcm = pcm_queue.get_nowait()
        if len(pcm) < frames:
            outdata[:len(pcm)] = pcm / 32768.0
            outdata[len(pcm):] = 0
        else:
            outdata[:] = pcm[:frames] / 32768.0
    except:
        outdata[:] = 0  


with sd.OutputStream(samplerate=SAMPLERATE, channels=CHANNELS,
                     blocksize=CHUNK, dtype='float32',
                     callback=audio_callback,
                     latency='low'):
    print("Receiving Opus audio with low latency... Press Ctrl+C to stop")
    try:
        while True:
            sd.sleep(1000)
    except KeyboardInterrupt:
        print("Stopped")