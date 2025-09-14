# sender_opus_async.py

import socket

import threading

import sounddevice as sd

import numpy as np

import ctypes

import opuslib

from opuslib import Encoder

from queue import Queue

import os





DEST_IP = '192.168.110.70'

DEST_PORT = 2774

SAMPLERATE = 48000

CHANNELS = 2

CHUNK = 480       

APPLICATION = 'audio'

QUEUE_MAXSIZE = 10

MAX_PACKET_SIZE = 1500




sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)





encoder = Encoder(SAMPLERATE, CHANNELS, APPLICATION)





pcm_queue = Queue(maxsize=QUEUE_MAXSIZE)





def input_callback(indata, frames, time, status):


    pcm = (indata * 32767).astype(np.int16)

    try:

        pcm_queue.put_nowait(pcm.copy())

    except:

        pass  



def send_thread():

    while True:

        pcm = pcm_queue.get() 

        pcm_bytes = pcm.tobytes()

        packet = encoder.encode(pcm_bytes, CHUNK)

        sock.sendto(packet, (DEST_IP, DEST_PORT))



threading.Thread(target=send_thread, daemon=True).start()


with sd.InputStream(samplerate=SAMPLERATE, channels=CHANNELS,

                    blocksize=CHUNK, dtype='float32',

                    callback=input_callback, latency='low'):

    print("Streaming with Opus (async sender)... Press Ctrl+C to stop")

    try:

        while True:

            sd.sleep(1000)

    except KeyboardInterrupt:

        print("Stopped")