import asyncio
import json
import numpy as np
import websockets
import requests
from pypinyin import pinyin, Style
import ollama
import io
import wave
import torch
from collections import deque  

from silero_vad import load_silero_vad, VADIterator

WHISPER_SERVER_URL = "http://127.0.0.1:8080/inference"

vad_model = load_silero_vad()

async def process_completed_phrase(audio_chunks, websocket):
    if not audio_chunks:
        return

    cleaned_chunks = [np.atleast_1d(chunk) for chunk in audio_chunks if np.size(chunk) > 0]
    if not cleaned_chunks:
        return

    audio_data = np.concatenate(cleaned_chunks).astype(np.float32)

    if len(audio_data) < 8000:
        print(" -> Phrase too short to be speech, dropping artifact.")
        return

    print("Processing phrase via GPU Whisper Server...")

    pcm_16 = (audio_data * 32767.0).astype(np.int16)
    
    wav_io = io.BytesIO()
    with wave.open(wav_io, 'wb') as wav_file:
        wav_file.setnchannels(1)
        wav_file.setsampwidth(2) 
        wav_file.setframerate(16000)
        wav_file.writeframes(pcm_16.tobytes())
    wav_bytes = wav_io.getvalue()

    try:
        files = {'file': ('audio.wav', wav_bytes, 'audio/wav')}
        data = {'language': 'zh', 'response_format': 'json'}
        
        response = requests.post(WHISPER_SERVER_URL, files=files, data=data, timeout=10.0)
        
        if response.status_code != 200:
            print(f"Whisper Server Error ({response.status_code}): {response.text}")
            return
            
        chinese_text = response.json().get("text", "").strip()
        
        if not chinese_text:
            print("Speech detected, but no decipherable text could be transcribed.")
            return

        print(f"[Transcription]: {chinese_text}")

        pinyin_list = pinyin(chinese_text, style=Style.TONE)
        pinyin_text = " ".join([item[0] for item in pinyin_list])
        print(f"[Pinyin]: {pinyin_text}")

        prompt = (
            f"Translate the following Chinese text into natural, conversational English. "
            f"Provide only the translation text, do not include notes, quotes, or explanations:\n{chinese_text}"
        )
        
        ollama_response = ollama.generate(
            model='qwen2.5:1.5b',
            prompt=prompt
        )
        english_translation = ollama_response['response'].strip()
        print(f"[Translation]: {english_translation}\n")

        payload = {
            "hanzi": chinese_text,
            "pinyin": pinyin_text,
            "translation": english_translation
        }
        
        display_string = f"{chinese_text}\n{pinyin_text}\n\n{english_translation}"
        await websocket.send(display_string)

    except requests.exceptions.Timeout:
        print(" -> [ERROR] GPU Whisper Server timed out! Skipping phrase.")
    except Exception as e:
        print(f"Error during execution pipeline: {e}")


async def handle_esp32_stream(websocket):
    print(f"--- ESP32 Connected from {websocket.remote_address} ---")
    
    vad_iterator = VADIterator(
        model=vad_model,
        sampling_rate=16000,
        threshold=0.50,         
        min_silence_duration_ms=600
    )
    
    audio_chunks = []
    speech_active = False
    
    pre_speech_buffer = deque(maxlen=15) 
    
    audio_byte_buffer = b""
    REQUIRED_BYTE_LENGTH = 1024 

    try:
        async for message in websocket:
            if isinstance(message, str):
                print(f"Received text message from ESP32: {message}")
                continue

            audio_byte_buffer += message

            while len(audio_byte_buffer) >= REQUIRED_BYTE_LENGTH:
                chunk_bytes = audio_byte_buffer[:REQUIRED_BYTE_LENGTH]
                audio_byte_buffer = audio_byte_buffer[REQUIRED_BYTE_LENGTH:]

                chunk = np.frombuffer(chunk_bytes, dtype=np.int16).astype(np.float32) / 32768.0
                chunk_tensor = torch.from_numpy(chunk)
                
                vad_output = vad_iterator(chunk_tensor)
                
                if vad_output is not None:
                    if "start" in vad_output:
                        print("Speech started...")
                        speech_active = True
                        audio_chunks = list(pre_speech_buffer)
                        pre_speech_buffer.clear()
                        
                    if "end" in vad_output:
                        print("Speech ended.")
                        speech_active = False
                        asyncio.create_task(process_completed_phrase(list(audio_chunks), websocket))
                        audio_chunks = []

                if speech_active:
                    audio_chunks.append(chunk)
                else:
                    pre_speech_buffer.append(chunk)

    except websockets.exceptions.ConnectionClosed:
        print(f"--- ESP32 Disconnected {websocket.remote_address} ---")
    except Exception as e:
        print(f"Core Server Error: {e}")
    finally:
        if hasattr(vad_iterator, 'triggered'):
            vad_iterator.triggered = False
            vad_iterator.temp_end = 0
            vad_iterator.current_sample = 0


async def main():
    async with websockets.serve(handle_esp32_stream, "0.0.0.0", 8765):
        print("Test Server running smoothly on port 8765. Listening for ESP32 stream...")
        await asyncio.Future()

if __name__ == "__main__":
    asyncio.run(main())