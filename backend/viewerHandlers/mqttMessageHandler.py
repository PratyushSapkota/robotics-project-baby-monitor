from fastapi import WebSocket
import json
import logging
from datalogger import DataLogger

logger = logging.getLogger("MQTT Message Handler")


async def handleVIn(self, message):
    if message["VInType"] == "led":
        topic = f"node-1/VIn/{message['pin']}"
        payload = message["status"]
        await self.mqtt.broadcast_message(topic=topic, message=payload)
        return

    if message["VInType"] == "rgb-led":
        topic = "node-1/VIn/rgb-led"
        channel = message["channel"]
        value = message["value"]
        payload = f"{channel}:{value}"
        await self.mqtt.broadcast_message(topic=topic, message=payload)
        return


async def handleDHT(self, mqtt_message):
    viewer = self.viewer
    dataLogger: DataLogger = self.dataLogger
    try:
        message = json.loads(mqtt_message)
    except Exception as e:
        logger.warning(e)
    logger.info("Got temp")
    await viewer.broadcast_status(message)
    dataLogger.logTemperature(message["temperature"], message["humidity"])


async def handleLedChange(self, message):
    await self.viewer.broadcast_status({"type": "led_button", "state": message})


async def handleNoise(self, message):
    try:
        message = int(message)
    except Exception as e:
        logger.warning(e)

    if not message:
        return

    dataLogger: DataLogger = self.dataLogger
    dataLogger.logMicrophone()
