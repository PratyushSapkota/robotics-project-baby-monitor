from amqtt.broker import Broker
from amqtt.client import MQTTClient
from fastapi import WebSocket
from viewerHandlers.mqttMessageHandler import handleDHT, handleLedChange, handleNoise
from discord_bot import DiscordBot
import logging

MQTT_PORT = 1883

logger = logging.getLogger("mqtt")


class MQTTServer:
    broker_config = {
        "listeners": {
            "default": {
                "type": "tcp",
                "bind": f"0.0.0.0:{MQTT_PORT}",
            }
        },
        "auth": {"allow-anonymous": True},
    }

    def __init__(self, discord, dataLogger):
        self.broker = Broker(self.broker_config)
        self.client = MQTTClient()
        self._listener_connected = False
        self.discord: DiscordBot = discord
        self.dataLogger = dataLogger

    async def connect_listener(self):
        await self.client.connect(f"mqtt://localhost:{MQTT_PORT}")
        self._listener_connected = True
        await self.client.subscribe([("#", 0)])
        logger.info("MQTT Listener connected")
        while True:
            message = await self.client.deliver_message()
            packet = message.publish_packet

            topic = packet.variable_header.topic_name
            payload = packet.data.decode()
            logger.info(f"[MQTT] {topic}")
            await self.process_message(topic=topic, payload=payload)

    async def broadcast_message(self, topic, message: str):
        try:
            message = message.encode()
            await self.client.publish(topic, message)
            await self.discord.sendMessage(f"@everyone baby has shitted")
            # logger.info(f"sent message: {topic} -> {message}")
        except Exception as e:
            logger.error(e)

    async def process_message(self, topic: str, payload: str):
        if "node-1/sensor/dht" in topic:
            await handleDHT(self, payload)
            return
        elif "node-1/sensor/mic" in topic:
            await handleNoise(self, payload)
            return
        elif "node-1/red-update" in topic:
            await handleLedChange(self, payload)

    async def start(self):
        await self.broker.start()
        logger.info("MQTT Server Started")

    async def stop(self):
        if self._listener_connected:
            await self.client.disconnect()
            self._listener_connected = False

        await self.broker.shutdown()
        logger.info("MQTT Server Stopped")

    def setViewer(self, viewer):
        self.viewer = viewer
