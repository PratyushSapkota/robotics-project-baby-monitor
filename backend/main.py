from __future__ import annotations

import asyncio
import logging
import traceback
from contextlib import suppress

from fastapi import FastAPI, WebSocket
from fastapi.middleware.cors import CORSMiddleware
from camera import Camera
from mqttServer import MQTTServer
from viewer import Viewer
from discord_bot import DiscordBot
from datalogger import DataLogger
import os
from dotenv import load_dotenv
load_dotenv()
TOKEN = os.getenv("TOKEN")

logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s %(levelname)s %(name)s: %(message)s",
)


class SuppressMQTTAsyncioErrors(logging.Filter):
    def filter(self, record: logging.LogRecord) -> bool:
        if record.name != "asyncio" or not record.exc_info:
            return True

        exc_trace = "".join(traceback.format_exception(*record.exc_info))
        return "/site-packages/amqtt/" not in exc_trace


# Keep the embedded MQTT broker quiet so it does not drown out app logs.
logging.getLogger("amqtt").setLevel(logging.CRITICAL)
logging.getLogger("transitions").setLevel(logging.CRITICAL)

_mqtt_asyncio_filter = SuppressMQTTAsyncioErrors()
asyncio_logger = logging.getLogger("asyncio")
asyncio_logger.addFilter(_mqtt_asyncio_filter)
for handler in logging.getLogger().handlers:
    handler.addFilter(_mqtt_asyncio_filter)

app = FastAPI(title="ESP32 Camera Backend")
app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_credentials=False,
    allow_methods=["*"],
    allow_headers=["*"],
)

camera = Camera()
dataLogger = DataLogger("database.db")

discord = DiscordBot(
    token=TOKEN, channel_id=1488423343685107977
)  # 1488423343685107977, 1488423343685107977
mqtt_server = MQTTServer(discord=discord, dataLogger=dataLogger)
viewer = Viewer(
    start_stream=camera.start_stream,
    end_stream=camera.end_stream,
    get_status=camera.get_status_message,
    mqtt=mqtt_server,
)
mqtt_server.setViewer(viewer)
camera.set_frame_handler(viewer.broadcast_frame)


async def handle_camera_status(message: dict) -> None:
    await viewer.broadcast_status(message)

    if (
        message["camera"] == "online"
        and await viewer.has_active_viewers()
        and not message["is-streaming"]
    ):
        await camera.start_stream()


camera.set_status_handler(handle_camera_status)


@app.on_event("startup")
async def startup() -> None:
    await mqtt_server.start()
    app.state.discord_task = asyncio.create_task(discord.start())
    app.state.mqtt_listener = asyncio.create_task(mqtt_server.connect_listener())
    app.state.camera_watchdog = asyncio.create_task(camera.watch_heartbeat())


@app.on_event("shutdown")
async def shutdown() -> None:
    mqtt_listener = app.state.mqtt_listener
    camera_watchdog = app.state.camera_watchdog
    discord_task = app.state.discord_task

    mqtt_listener.cancel()
    camera_watchdog.cancel()
    discord_task.cancel()

    with suppress(asyncio.CancelledError):
        await mqtt_listener
    with suppress(asyncio.CancelledError):
        await camera_watchdog
    with suppress(asyncio.CancelledError):
        await discord_task

    await discord.client.close()
    await mqtt_server.stop()


@app.websocket("/ws/camera")
async def camera_websocket(websocket: WebSocket) -> None:
    await camera.handle_socket(websocket)


@app.websocket("/ws/viewer")
async def viewer_websocket(websocket: WebSocket) -> None:
    await viewer.handle_socket(websocket)


@app.get("/health")
async def health() -> dict:
    return {
        "camera": await camera.snapshot(),
        "viewers": await viewer.snapshot(),
    }


@app.get("/data/microphone")
async def microphoneData():
    return dataLogger.getMicrophoneLast6Hours()


@app.get("/data/temperature")
async def temperatureData():
    return dataLogger.getTemperatureLast6Hours()
