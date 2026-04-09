from __future__ import annotations

import asyncio
from typing import Set

from fastapi import FastAPI, Request, WebSocket
from fastapi.responses import JSONResponse
from fastapi.templating import Jinja2Templates

from esp32_camera_connection import Esp32CameraConnection


app = FastAPI(title="ESP32 Camera Backend")
templates = Jinja2Templates(directory="templates")


camera = Esp32CameraConnection()
viewer_sockets: Set[WebSocket] = set()
state_lock = asyncio.Lock()


# =========================================
# HELPERS
# =========================================

async def maybe_start_stream() -> None:
    viewer_count = len(viewer_sockets)
    connected = await camera.is_connected()
    streaming = await camera.is_streaming()

    async with state_lock:
        debug_state = {
            "connected": connected,
            "streaming": streaming,
            "viewer_count": viewer_count,
        }
        print("maybe_start_stream:", debug_state)
        should_start = (
            connected and
            not streaming and
            viewer_count > 0
        )

    if should_start:
        ok = await camera.send_command({
            "type": "start_stream",
            "fps": 8,
            "quality": 12,
            "frame_size": "QVGA",
        })
        print("maybe_start_stream result:", ok)

        if ok:
            await camera.set_streaming(True)


async def maybe_stop_stream() -> None:
    viewer_count = len(viewer_sockets)
    connected = await camera.is_connected()
    streaming = await camera.is_streaming()

    async with state_lock:
        should_stop = (
            connected and
            streaming and
            viewer_count == 0
        )

    if should_stop:
        print("maybe_stop_stream: sending stop_stream")
        ok = await camera.send_command({
            "type": "stop_stream",
        })

        if ok:
            await camera.set_streaming(False)


async def broadcast_binary_to_viewers(payload: bytes) -> None:
    dead = []

    for ws in list(viewer_sockets):
        try:
            await ws.send_bytes(payload)
        except Exception as e:
            print("viewer send failed:", e)
            dead.append(ws)

    if dead:
        async with state_lock:
            for ws in dead:
                viewer_sockets.discard(ws)
            print("Removed dead viewers. Viewer count:", len(viewer_sockets))


# =========================================
# ROUTES
# =========================================

@app.get("/")
async def index(request: Request):
    return templates.TemplateResponse(
        request=request,
        name="index.html",
        context={"title": "ESP32 Camera Viewer"},
    )


@app.get("/health")
async def health():
    camera_state = await camera.snapshot()

    async with state_lock:
        return JSONResponse({
            "camera_connected": camera_state["connected"],
            "camera_streaming": camera_state["streaming"],
            "device_id": camera_state["device_id"],
            "viewer_count": len(viewer_sockets),
            "last_seen": camera_state["last_seen"],
            "last_frame_size": camera_state["last_frame_size"],
            "last_frame_ts": camera_state["last_frame_ts"],
        })


# =========================================
# CAMERA WEBSOCKET
# =========================================

@app.websocket("/ws/camera")
async def camera_ws(websocket: WebSocket):
    await camera.handle_websocket(websocket, broadcast_binary_to_viewers)


# =========================================
# VIEWER WEBSOCKET
# =========================================

@app.websocket("/ws/view")
async def viewer_ws(websocket: WebSocket):
    await websocket.accept()
    print("Viewer connected")

    async with state_lock:
        viewer_sockets.add(websocket)
        print("Viewer count:", len(viewer_sockets))

    await maybe_start_stream()

    try:
        while True:
            msg = await websocket.receive_text()
            print("Viewer text:", msg)
    except WebSocketDisconnect:
        print("Viewer disconnected")
    except Exception as e:
        print("Viewer websocket error:", e)
    finally:
        async with state_lock:
            viewer_sockets.discard(websocket)
            print("Viewer count:", len(viewer_sockets))

        await maybe_stop_stream()
