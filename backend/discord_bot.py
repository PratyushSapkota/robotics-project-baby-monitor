import discord
from discord.ext import commands
import requests
import os

class DiscordBot:
    def __init__(self, token: str, prefix: str = ".", channel_id: int = None):
        self.token = token
        self.prefix = prefix
        self.channel_id = channel_id

        # Intents setup
        intents = discord.Intents.default()
        intents.message_content = True
        intents.members = True

        self.client = commands.Bot(command_prefix=self.prefix, intents=intents)

        self._register_events()
        self._register_commands()

    async def print_channels(self):
        """Print all channels the bot can see."""
        for guild in self.client.guilds:
            print(f"\n{guild.name}:")
            for channel in guild.channels:
                print(f"  [{channel.type}] {channel.name} — ID: {channel.id}")

    async def sendMessage(self, message: str):
        """Send a message to the predefined channel."""
        if self.channel_id is None:
            print("No channel ID set.")
            return

        channel = self.client.get_channel(self.channel_id)
        if channel is None:

            print(f"Channel {self.channel_id} not found.")
            await self.print_channels()
            return

        await channel.send(message)

    def _register_events(self):

        @self.client.event
        async def on_ready():
            print(f"Logged in as {self.client.user}")
            activity = discord.Game(name=f"{self.prefix}help", type=3)
            await self.client.change_presence(
                status=discord.Status.online, activity=activity
            )

        @self.client.event
        async def on_command_error(ctx, error):
            if isinstance(error, commands.CommandOnCooldown):
                await ctx.send(f"**Try after {round(error.retry_after, 2)} seconds.**")

    def _register_commands(self):
        """Register all bot commands. Add new commands here."""

        # ── Placeholder slots — uncomment and fill in to add commands ─────────

        # @self.client.command()
        # @commands.cooldown(1, 10, commands.BucketType.channel)
        # async def meme(ctx):
        #     pass

        # @self.client.command()
        # @commands.cooldown(1, 10, commands.BucketType.channel)
        # async def nsfw(ctx):
        #     pass

        # @self.client.command()
        # @commands.cooldown(1, 10, commands.BucketType.channel)
        # async def ping(ctx):
        #     pass

    async def start(self):
        """Start the bot within an existing event loop (e.g. FastAPI/uvicorn)."""
        await self.client.start(self.token)

    def run(self):
        """Standalone run — only use this outside of an existing event loop."""
        self.client.run(self.token)


# ── Entry point ───────────────────────────────────────────────────────────────
if __name__ == "__main__":
    bot = DiscordBot(token="YOUR_TOKEN_HERE", prefix=".", channel_id=123456789)
    bot.run()
