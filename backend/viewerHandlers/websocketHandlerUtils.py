import json
import logging
from dataclasses import dataclass

from fastapi import WebSocket

logger = logging.getLogger("viewer")


@dataclass
class ViewerClient:
    device_id: str
    wants_view: bool = False


async def snapshot(self) -> dict:
    async with self._lock:
        total = len(self._clients)
        active = active_viewer_count_locked(self)

    return {
        "connected": total,
        "active-viewers": active,
    }


async def has_active_viewers(self) -> bool:
    async with self._lock:
        return active_viewer_count_locked(self) > 0


async def broadcast_status(self, message: dict) -> None:
    dead: list[WebSocket] = []

    async with self._lock:
        sockets = list(self._clients.keys())

    for websocket in sockets:
        try:
            await websocket.send_text(json.dumps(message, separators=(",", ":")))
        except Exception:
            dead.append(websocket)

    for websocket in dead:
        await remove_client(self, websocket)


async def broadcast_frame(self, payload: bytes) -> None:
    dead: list[WebSocket] = []

    async with self._lock:
        targets = [
            websocket
            for websocket, client in self._clients.items()
            if client.wants_view
        ]

    for websocket in targets:
        try:
            await websocket.send_bytes(payload)
        except Exception:
            dead.append(websocket)

    for websocket in dead:
        await remove_client(self, websocket)


async def known_viewer(self, websocket: WebSocket) -> bool:
    async with self._lock:
        client = self._clients.get(websocket)

    if client is None:
        logger.warning("viewer sent message before join")
        return False

    return True


async def remove_client(self, websocket: WebSocket) -> None:
    should_stop = False
    removed_id = None

    async with self._lock:
        client = self._clients.pop(websocket, None)
        if client is None:
            return

        removed_id = client.device_id
        if client.wants_view and active_viewer_count_locked(self) == 0:
            should_stop = True

    logger.info("viewer removed: %s", removed_id)

    if should_stop:
        await self._end_stream()


def active_viewer_count_locked(self) -> int:
    return sum(1 for client in self._clients.values() if client.wants_view)
