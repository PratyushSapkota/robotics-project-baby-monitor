import sqlite3
from datetime import datetime, timedelta
import time


class DataLogger:
    def __init__(self, filename):
        self.database = sqlite3.connect(filename)
        self.database.row_factory = sqlite3.Row
        self.cursor = self.database.cursor()
        self._ensure_tables()

    def _ensure_tables(self):
        self.cursor.execute(
            """
        CREATE TABLE IF NOT EXISTS microphone_logs (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            ts INTEGER
        )
        """
        )

        self.cursor.execute(
            """
        CREATE TABLE IF NOT EXISTS temperature_logs (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            ts INTEGER,
            t REAL,
            h REAL
        )
        """
        )
        self.database.commit()

    def _now(self):
        return int(time.time())

    def _six_hours_ago(self):
        return int(time.time()) - (6 * 60 * 60)

    def logMicrophone(self):
        timestamp = self._now()
        self.cursor.execute(
            """
        INSERT INTO microphone_logs (ts)
        VALUES (?)
        """,
            (timestamp,),
        )
        self.database.commit()

    def logTemperature(self, temp, humidity):
        timestamp = self._now()
        self.cursor.execute(
            """
        INSERT INTO temperature_logs (ts, t, h)
        VALUES (?, ?, ?)
        """,
            (timestamp, temp, humidity),
        )
        self.database.commit()

    def getMicrophoneLast6Hours(self):
        cutoff = self._six_hours_ago()
        self.cursor.execute(
            """
        SELECT ts
        FROM microphone_logs
        WHERE ts >= ?
        ORDER BY ts ASC
        """,
            (cutoff,),
        )

        return [dict(row) for row in self.cursor.fetchall()]

    def getTemperatureLast6Hours(self):
        cutoff = self._six_hours_ago()
        self.cursor.execute(
            """
        SELECT ts, t, h
        FROM temperature_logs
        WHERE ts >= ?
        ORDER BY ts ASC
        """,
            (cutoff,),
        )

        return [dict(row) for row in self.cursor.fetchall()]

    def close(self):
        self.database.close()
