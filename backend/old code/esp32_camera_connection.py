from __future__ import annotations

import asyncio
import json
import time
from dataclasses import asdict, dataclass
from typing import Awaitable, Callable, Optional

from fastapi import WebSocket, WebSocketDisconnect


@dataclass
class CameraConnectionState:
    websocket: Optional[WebSocket] = None
    device_id: Optional[str] = None
    connected: bool = False
    streaming: bool = False
    last_seen: float = 0.0
    last_frame_size: int = 0
    last_frame_ts: float = 0.0


class Esp32CameraConnection:
    def __init__(self) -> None:
        self._state = CameraConnectionState()
        self._lock = asyncio.Lock()

    async def snapshot(self) -> dict:
        async with self._lock:
            return asdict(self._state)

    async def is_connected(self) -> bool:
        async with self._lock:
            return self._state.connected

    async def is_streaming(self) -> bool:
        async with self._lock:
            return self._state.streaming

    async def set_streaming(self, enabled: bool) -> None:
        async with self._lock:
            self._state.streaming = enabled

    async def send_command(self, message: dict) -> bool:
        async with self._lock:
            ws = self._state.websocket

        if ws is None:
            print("send_camera_command: no camera websocket")
            return False

        try:
            print("Sending to camera:", message)
            await ws.send_text(json.dumps(message, separators=(",", ":")))
            return True
        except Exception as exc:
            print("send_camera_command failed:", exc)
            await self._clear_state()
            return False

    async def handle_websocket(
        self,
        websocket: WebSocket,
        on_frame: Callable[[bytes], Awaitable[None]],
    ) -> None:
        await websocket.accept()
        print("Camera socket accepted")

        async with self._lock:
            if self._state.websocket is not None:
                print("Rejecting extra camera connection")
                await websocket.send_text(json.dumps({
                    "type": "error",
                    "message": "camera already connected",
                }))
                await websocket.close()
                return

            self._state.websocket = websocket
            self._state.connected = True
            self._state.streaming = False
            self._state.last_seen = time.time()
            print("Camera marked connected")

        try:
            while True:
                message = await websocket.receive()

                if "text" in message and message["text"] is not None:
                    await self._handle_text_message(message["text"])
                elif "bytes" in message and message["bytes"] is not None:
                    await self._handle_binary_message(message["bytes"], on_frame)

        except WebSocketDisconnect:
            print("Camera websocket disconnected")
        except Exception as exc:
            print("Camera websocket error:", exc)
        finally:
            await self._clear_state()
            print("Camera state cleared")

    async def _handle_text_message(self, raw: str) -> None:
        print("Camera text:", raw)

        try:
            data = json.loads(raw)
        except json.JSONDecodeError:
            print("Invalid JSON from camera")
            return

        msg_type = data.get("type")
        now = time.time()

        async with self._lock:
            self._state.last_seen = now

            if msg_type == "hello":
                self._state.device_id = data.get("device_id", "unknown")
                print("Camera hello from:", self._state.device_id)
            elif msg_type == "heartbeat":
                pass
            elif msg_type == "stream_state":
                self._state.streaming = bool(data.get("enabled", False))
                print("Camera streaming state updated:", self._state.streaming)
            elif msg_type == "frame_meta":
                self._state.last_frame_size = int(data.get("size", 0))
                self._state.last_frame_ts = now
                print("Camera frame meta:", self._state.last_frame_size)
            elif msg_type == "camera_error":
                print("Camera reported error:", data)

    async def _handle_binary_message(
        self,
        payload: bytes,
        on_frame: Callable[[bytes], Awaitable[None]],
    ) -> None:
        now = time.time()
        print(f"Got binary frame: {len(payload)} bytes")

        async with self._lock:
            self._state.last_seen = now
            self._state.last_frame_size = len(payload)
            self._state.last_frame_ts = now

        await on_frame(payload)

    async def _clear_state(self) -> None:
        async with self._lock:
            self._state.websocket = None
            self._state.connected = False
            self._state.streaming = False
            self._state.device_id = None
            self._state.last_seen = time.time()
