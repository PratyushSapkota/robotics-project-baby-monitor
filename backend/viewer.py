from __future__ import annotations

import asyncio
import json
import logging
from typing import Awaitable, Callable
from mqttServer import MQTTServer
from fastapi import WebSocket, WebSocketDisconnect

from viewerHandlers import (
    mqttMessageHandler,
    websocketMessageHandler,
    websocketHandlerUtils,
)
from viewerHandlers.websocketHandlerUtils import ViewerClient

logger = logging.getLogger("viewer")


ControlAction = Callable[[], Awaitable[bool]]
StatusGetter = Callable[[], Awaitable[dict]]


class Viewer:
    def __init__(
        self,
        start_stream: ControlAction,
        end_stream: ControlAction,
        get_status: StatusGetter,
        mqtt: MQTTServer,
    ) -> None:
        self._start_stream = start_stream
        self._end_stream = end_stream
        self._get_status = get_status
        self._clients: dict[WebSocket, ViewerClient] = {}
        self._lock = asyncio.Lock()
        self._counter = 0
        self.mqtt: MQTTServer = mqtt

    async def snapshot(self) -> dict:
        return await websocketHandlerUtils.snapshot(self)

    async def has_active_viewers(self) -> bool:
        return await websocketHandlerUtils.has_active_viewers(self)

    async def handle_socket(self, websocket: WebSocket) -> None:
        await websocket.accept()
        logger.info("viewer websocket connected")

        try:
            while True:
                raw = await websocket.receive_text()
                await self._handle_text(raw, websocket)
        except WebSocketDisconnect:
            logger.info("viewer websocket disconnected")
        except Exception:
            logger.exception("viewer websocket error")
        finally:
            await websocketHandlerUtils.remove_client(self, websocket)

    async def broadcast_status(self, message: dict) -> None:
        await websocketHandlerUtils.broadcast_status(self, message)

    async def broadcast_frame(self, payload: bytes) -> None:
        await websocketHandlerUtils.broadcast_frame(self, payload)

    async def _handle_text(self, raw: str, websocket: WebSocket) -> None:
        try:
            message = json.loads(raw)
        except json.JSONDecodeError:
            logger.warning("viewer sent invalid JSON")
            return

        message_type = message.get("type")

        if message_type == "join":
            await websocketMessageHandler._handle_join(self, message, websocket)
            return

        if not await websocketHandlerUtils.known_viewer(self, websocket):
            return

        if message_type == "request-view":
            await websocketMessageHandler._handle_request_view(self, websocket)
            return

        if message_type == "end-view":
            await websocketMessageHandler._handle_end_view(self, websocket)
            return

        if message_type == "exit":
            logger.info("viewer requested exit")
            await websocket.close()
            return

        if message_type == "VIn":
            await mqttMessageHandler.handleVIn(self, message)
            return

        if message_type == "fake-temp":
            await self.mqtt.broadcast_message("node-1/fakeTemp", message["value"])
            return

        logger.warning("viewer sent unsupported message type: %s", message_type)
