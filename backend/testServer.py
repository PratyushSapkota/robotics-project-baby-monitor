import asyncio
from amqtt.broker import Broker # type: ignore
from amqtt.client import MQTTClient # type: ignore

PORT = 1883

config = {
    "listeners": {
        "default": {
            "type": "tcp",
            "bind": f"0.0.0.0:{PORT}",
        }
    },
    "auth": {"allow-anonymous": True},
}


async def main():
    broker = Broker(config)
    await broker.start()

    client = MQTTClient()
    await client.connect(f"mqtt://localhost:{PORT}")
    await client.subscribe([("test/in", 0)])

    print("Broker + listener started")

    while True:
        message = await client.deliver_message()
        packet = message.publish_packet

        topic = packet.variable_header.topic_name
        payload = packet.data.decode()

        print(f"received: {topic} -> {payload}")

        reply = f"ack:{payload}"
        await client.publish("test/out", reply.encode())

        print(f"sent: test/out -> {reply}")


asyncio.run(main())