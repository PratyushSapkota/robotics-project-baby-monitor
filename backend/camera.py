from __future__ import annotations

import asyncio
import json
import logging
import time
from dataclasses import asdict, dataclass
from typing import Awaitable, Callable, Optional

from fastapi import WebSocket, WebSocketDisconnect


logger = logging.getLogger("camera")

HEARTBEAT_TIMEOUT_SECONDS = 60
WATCH_INTERVAL_SECONDS = 2


StatusHandler = Callable[[dict], Awaitable[None]]
FrameHandler = Callable[[bytes], Awaitable[None]]


@dataclass
class CameraState:
    device_id: str = "camera01"
    websocket: Optional[WebSocket] = None
    online: bool = False
    is_connected: bool = False
    is_streaming: bool = False
    memory_status: int = 0
    last_seen: float = 0.0


class Camera:
    def __init__(self) -> None:
        self._state = CameraState()
        self._lock = asyncio.Lock()
        self._status_handler: Optional[StatusHandler] = None
        self._frame_handler: Optional[FrameHandler] = None

    def set_status_handler(self, handler: StatusHandler) -> None:
        self._status_handler = handler

    def set_frame_handler(self, handler: FrameHandler) -> None:
        self._frame_handler = handler

    async def snapshot(self) -> dict:
        async with self._lock:
            state = asdict(self._state)
            state.pop("websocket", None)
            return state

    async def get_status_message(self) -> dict:
        await self.mark_dead_if_stale()
        async with self._lock:
            return {
                "type": "devices-status",
                "camera": "online" if self._state.online else "offline",
                "device-id": self._state.device_id,
                "memory-status": self._state.memory_status,
                "is-connected": self._state.is_connected,
                "is-streaming": self._state.is_streaming,
            }

    async def start_stream(self) -> bool:
        sent = await self._send_json(
            {
                "type": "start-stream",
                "device-id": self._state.device_id,
                "start-message": "start-stream",
            }
        )
        if sent:
            logger.info("stream start requested for %s", self._state.device_id)
        return sent

    async def end_stream(self) -> bool:
        sent = await self._send_json(
            {
                "type": "end-stream",
                "device-id": self._state.device_id,
                "end-stream": "end-stream",
            }
        )
        if sent:
            logger.info("stream stop requested for %s", self._state.device_id)
        return sent

    async def handle_socket(self, websocket: WebSocket) -> None:
        await websocket.accept()

        async with self._lock:
            if self._state.websocket is not None:
                logger.warning("rejected extra camera websocket")
                await websocket.close(code=1008)
                return

            self._state.websocket = websocket

        logger.info("camera websocket connected")

        try:
            while True:
                message = await websocket.receive()

                if message.get("text") is not None:
                    await self._handle_text(message["text"], websocket)
                    continue

                if message.get("bytes") is not None:
                    await self._handle_frame(message["bytes"], websocket)
        except WebSocketDisconnect:
            logger.info("camera websocket disconnected")
        except Exception:
            logger.exception("camera websocket error")
        finally:
            await self._clear_socket(websocket)

    async def watch_heartbeat(self) -> None:
        while True:
            changed = await self.mark_dead_if_stale()
            if changed:
                await self._broadcast_status()
            await asyncio.sleep(WATCH_INTERVAL_SECONDS)

    async def mark_dead_if_stale(self) -> bool:
        async with self._lock:
            if not self._state.online:
                return False

            if time.time() - self._state.last_seen <= HEARTBEAT_TIMEOUT_SECONDS:
                return False

            self._state.online = False
            self._state.is_connected = False
            self._state.is_streaming = False
            self._state.memory_status = 0

        logger.warning("camera heartbeat timed out; marked offline")
        return True

    async def _handle_text(self, raw: str, websocket: WebSocket) -> None:
        try:
            message = json.loads(raw)
        except json.JSONDecodeError:
            logger.warning("camera sent invalid JSON")
            return

        message_type = message.get("type")

        if message_type == "join":
            await self._handle_join(message, websocket)
            return

        if not await self._valid_device(message):
            return

        if message_type == "heartbeat":
            await self._handle_heartbeat(message)
            return

        if message_type == "exit":
            logger.info("camera requested exit")
            await websocket.close()
            return

        logger.warning("camera sent unsupported message type: %s", message_type)

    async def _handle_join(self, message: dict, websocket: WebSocket) -> None:
        if message.get("joined") != "camera":
            logger.warning("camera join message missing joined=camera")
            await websocket.close(code=1003)
            return

        async with self._lock:
            self._state.online = True
            self._state.is_connected = True
            self._state.is_streaming = False
            self._state.memory_status = 0
            self._state.last_seen = time.time()
            device_id = self._state.device_id

        await self._send_json(
            {
                "type": "joined",
                "device-id": device_id,
            },
            websocket=websocket,
        )
        logger.info("camera joined as %s", device_id)
        await self._broadcast_status()

    async def _handle_heartbeat(self, message: dict) -> None:
        async with self._lock:
            self._state.online = True
            self._state.last_seen = time.time()
            self._state.memory_status = int(message.get("memory-status", 0))
            self._state.is_connected = bool(message.get("is-connected", True))
            self._state.is_streaming = bool(message.get("is-streaming", False))

        await self._broadcast_status()

    async def _handle_frame(self, payload: bytes, websocket: WebSocket) -> None:
        async with self._lock:
            if websocket is not self._state.websocket or not self._state.online:
                return
            self._state.last_seen = time.time()
            self._state.is_connected = True

        if self._frame_handler is not None:
            await self._frame_handler(payload)

    async def _valid_device(self, message: dict) -> bool:
        device_id = message.get("device-id")

        async with self._lock:
            expected = self._state.device_id
            joined = self._state.online

        if not joined:
            logger.warning("camera sent message before join")
            return False

        if device_id != expected:
            logger.warning("camera sent mismatched device-id: %s", device_id)
            return False

        return True

    async def _send_json(
        self,
        message: dict,
        websocket: Optional[WebSocket] = None,
    ) -> bool:
        if websocket is None:
            async with self._lock:
                websocket = self._state.websocket

        if websocket is None:
            return False

        try:
            await websocket.send_text(json.dumps(message, separators=(",", ":")))
            return True
        except Exception:
            logger.exception("failed sending control message to camera")
            return False

    async def _broadcast_status(self) -> None:
        if self._status_handler is None:
            return
        await self._status_handler(await self.get_status_message())

    async def _clear_socket(self, websocket: WebSocket) -> None:
        async with self._lock:
            if self._state.websocket is not websocket:
                return

            self._state.websocket = None
            self._state.online = False
            self._state.is_connected = False
            self._state.is_streaming = False
            self._state.memory_status = 0
            self._state.last_seen = time.time()

        await self._broadcast_status()
