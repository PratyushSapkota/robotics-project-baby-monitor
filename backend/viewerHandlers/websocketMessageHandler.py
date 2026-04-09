import logging
import json

from fastapi import WebSocket

logger = logging.getLogger("viewer")
from viewerHandlers.websocketHandlerUtils import ViewerClient, active_viewer_count_locked


async def _handle_join(self, message: dict, websocket: WebSocket) -> None:
    if message.get("joined") != "viewer":
        logger.warning("viewer join message missing joined=viewer")
        await websocket.close(code=1003)
        return

    async with self._lock:
        if websocket in self._clients:
            return

        self._counter += 1
        device_id = f"viewer{self._counter:02d}"
        self._clients[websocket] = ViewerClient(device_id=device_id)

    await websocket.send_text(
        json.dumps(
            {
                "type": "joined",
                "device-id": device_id,
            },
            separators=(",", ":"),
        )
    )
    logger.info("viewer joined as %s", device_id)
    await websocket.send_text(
        json.dumps(await self._get_status(), separators=(",", ":"))
    )


async def _handle_request_view(self, websocket: WebSocket) -> None:
    should_start = False
    device_id = ""

    async with self._lock:
        client = self._clients.get(websocket)
        if client is None:
            return

        device_id = client.device_id
        if not client.wants_view:
            client.wants_view = True
            should_start = active_viewer_count_locked(self) == 1

    logger.info("viewer requested stream: %s", device_id)

    if should_start:
        await self._start_stream()


async def _handle_end_view(self, websocket: WebSocket) -> None:
    should_stop = False
    device_id = ""

    async with self._lock:
        client = self._clients.get(websocket)
        if client is None:
            return

        device_id = client.device_id
        if client.wants_view:
            client.wants_view = False
            should_stop = active_viewer_count_locked(self) == 0

    logger.info("viewer ended stream: %s", device_id)

    if should_stop:
        await self._end_stream()
