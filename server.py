import asyncio
import websockets
import numpy as np
import torch
from silero_vad import load_silero_vad
import math

SAMPLE_RATE = 16000
CHUNK_SIZE = 512
CHUNK_BYTES = CHUNK_SIZE * 2
CHUNK_MS = CHUNK_SIZE / CHUNK_BYTES * 1000

def toTensor(chunk_bytes):
    audio_int16 = np.frombuffer(chunk_bytes, dtype=np.int16)
    audio_float32 = audio_int16.astype(np.float32) / 32768.0
    tensor = torch.from_numpy(audio_float32).unsqueeze(0) #[1, 512]
    return tensor

async def handler(websocket):
    print(f"ESP32 connected from {websocket.remote_address} in room {websocket.request.path}")

    model = load_silero_vad(onnx=True)
    model.reset_states()

    byte_buffer = bytearray()
    speech_buffer = bytearray()
    isSpeaking = False
    silenceCounter = 0
    slienceThreshold = 0.5
    bufferMS = 400
    maxSilenceChunks = math.ceil(bufferMS / CHUNK_MS)

    try:
        async for message in websocket:
            if isinstance(message, str):
                print(f"message recieved from ESP32: {message}")
                continue
            if isinstance(message, bytes):
                byte_buffer.extend(message)

                while len(byte_buffer) >= CHUNK_BYTES:
                    chunk_bytes = byte_buffer[:CHUNK_BYTES]
                    byte_buffer = byte_buffer[CHUNK_BYTES:]
                    
                    speechProb = (await asyncio.to_thread(model, toTensor(chunk_bytes), SAMPLE_RATE)).item()                    
                    if speechProb >= slienceThreshold:
                        isSpeaking = True
                        silenceCounter = 0
                        speech_buffer.extend(chunk_bytes)
                        print(f"Speech detected from: {websocket.request.path}")
                    elif isSpeaking:
                        speech_buffer.extend(chunk_bytes)
                        silenceCounter += 1

                        if silenceCounter >= maxSilenceChunks:
                            speech_buffer.clear()
                            isSpeaking = False
                            silenceCounter = 0
                            print(f"Speech stopped.")

    except websockets.exceptions.ConnectionClosed:
        print(f"ESP32 connection close {websocket.remote_address}")
        
async def main():
    async with websockets.serve(handler, "0.0.0.0", 8765):
        print("Test Server running smoothly on port 8765. Listening for ESP32 stream...")
        await asyncio.Future()

if __name__ == "__main__":
    asyncio.run(main())