import asyncio
import websockets

async def handler(websocket):
    print(f"ESP32 connected from {websocket.remote_address} in room {websocket.request.path}")
    try:
        async for message in websocket:
            if isinstance(message, str):
                print(f"message recieved from ESP32: {message}")
                continue
            if isinstance(message, bytes):
                print(f"Binary data recieved. Length: {len(message)}")
    except websockets.exceptions.ConnectionClosed:
        print(f"ESP32 connection close {websocket.remote_address}")
        
async def main():
    async with websockets.serve(handler, "0.0.0.0", 8765):
        print("Test Server running smoothly on port 8765. Listening for ESP32 stream...")
        await asyncio.Future()

if __name__ == "__main__":
    asyncio.run(main())