import { useCallback, useEffect, useState } from "react";
import {
  CartesianGrid,
  Line,
  LineChart,
  ResponsiveContainer,
  Tooltip,
  XAxis,
  YAxis,
} from "recharts";

const SIX_HOURS_MS = 6 * 60 * 60 * 1000;

function formatChartTime(timestamp) {
  return new Intl.DateTimeFormat([], {
    hour: "numeric",
    minute: "2-digit",
  }).format(timestamp);
}

function formatLastUpdated(timestamp) {
  return new Intl.DateTimeFormat([], {
    hour: "numeric",
    minute: "2-digit",
    second: "2-digit",
  }).format(timestamp);
}

function normalizeTemperatureHistory(payload, now) {
  if (!Array.isArray(payload)) {
    return [];
  }

  const windowStart = now - SIX_HOURS_MS;

  return payload
    .map((entry) => {
      const timestamp = Number(entry.ts) * 1000;
      const temperature = Number.parseFloat(entry.t);
      const humidity = Number.parseFloat(entry.h);

      return {
        humidity,
        temperature,
        ts: timestamp,
      };
    })
    .filter((entry) => {
      return (
        Number.isFinite(entry.ts) &&
        Number.isFinite(entry.temperature) &&
        Number.isFinite(entry.humidity) &&
        entry.ts >= windowStart &&
        entry.ts <= now
      );
    })
    .sort((left, right) => left.ts - right.ts);
}

function CustomTooltip({ active, label, payload }) {
  if (!active || !payload?.length) {
    return null;
  }

  const temperature = payload.find((entry) => entry.dataKey === "temperature");
  const humidity = payload.find((entry) => entry.dataKey === "humidity");

  return (
    <div className="history-tooltip">
      <strong>{formatChartTime(label)}</strong>
      {temperature ? <span>Temperature: {temperature.value.toFixed(2)} C</span> : null}
      {humidity ? <span>Humidity: {humidity.value.toFixed(2)} %</span> : null}
    </div>
  );
}

export function TemperatureHistoryCard() {
  const [data, setData] = useState([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState("");
  const [lastUpdated, setLastUpdated] = useState(null);
  const [timeWindow, setTimeWindow] = useState({
    end: Date.now(),
    start: Date.now() - SIX_HOURS_MS,
  });

  const fetchHistory = useCallback(async (signal) => {
    const baseUrl = import.meta.env.VITE_BACKEND_HTTP_URL;

    if (!baseUrl) {
      setData([]);
      setError("Missing VITE_BACKEND_HTTP_URL.");
      setLoading(false);
      return;
    }

    const now = Date.now();
    setLoading(true);
    setError("");

    try {
      const response = await fetch(
        `${baseUrl.replace(/\/$/, "")}/data/temperature`,
        { signal },
      );

      if (!response.ok) {
        throw new Error(`Request failed with status ${response.status}.`);
      }

      const payload = await response.json();
      setData(normalizeTemperatureHistory(payload, now));
      setTimeWindow({
        end: now,
        start: now - SIX_HOURS_MS,
      });
      setLastUpdated(now);
    } catch (fetchError) {
      if (fetchError.name === "AbortError") {
        return;
      }

      setData([]);
      setError(fetchError.message || "Unable to load chart data.");
    } finally {
      setLoading(false);
    }
  }, []);

  useEffect(() => {
    const abortController = new AbortController();
    fetchHistory(abortController.signal);

    return () => {
      abortController.abort();
    };
  }, [fetchHistory]);

  const handleRefresh = () => {
    fetchHistory();
  };

  const hasData = data.length > 0;

  return (
    <article className="dashboard-card history-card">
      <div className="card-header">
        <div>
          <h2 className="card-title">Temperature history</h2>
          <p className="history-meta">Timeline: 6 hours ago to now</p>
        </div>

        <button
          type="button"
          className="card-action-button"
          onClick={handleRefresh}
          disabled={loading}
        >
          {loading ? "Refreshing" : "Refresh"}
        </button>
      </div>

      <div className="history-chart-shell">
        {hasData ? (
          <ResponsiveContainer width="100%" height={280}>
            <LineChart data={data} margin={{ top: 12, right: 10, left: -16, bottom: 0 }}>
              <CartesianGrid stroke="rgba(125, 142, 170, 0.18)" strokeDasharray="4 4" />
              <XAxis
                dataKey="ts"
                domain={[timeWindow.start, timeWindow.end]}
                minTickGap={24}
                tickFormatter={formatChartTime}
                tickLine={false}
                type="number"
              />
              <YAxis
                axisLine={false}
                dataKey="temperature"
                tickLine={false}
                tickFormatter={(value) => `${value.toFixed(0)} C`}
                yAxisId="temperature"
              />
              <YAxis
                axisLine={false}
                dataKey="humidity"
                orientation="right"
                tickLine={false}
                tickFormatter={(value) => `${value.toFixed(0)} %`}
                yAxisId="humidity"
              />
              <Tooltip content={<CustomTooltip />} />
              <Line
                dataKey="temperature"
                dot={false}
                name="Temperature"
                stroke="#ff7a59"
                strokeWidth={2.5}
                type="monotone"
                yAxisId="temperature"
              />
              <Line
                dataKey="humidity"
                dot={false}
                name="Humidity"
                stroke="#1d6fff"
                strokeWidth={2.5}
                type="monotone"
                yAxisId="humidity"
              />
            </LineChart>
          </ResponsiveContainer>
        ) : (
          <div className="history-empty-state">
            <strong>{loading ? "Loading chart" : error ? "Unable to load chart" : "No data"}</strong>
            <p>
              {loading
                ? "Fetching the latest temperature and humidity history."
                : error || "No readings were returned for the last 6 hours."}
            </p>
          </div>
        )}
      </div>

      <div className="history-legend" aria-label="Chart legend">
        <span className="history-legend-item temperature">Temperature</span>
        <span className="history-legend-item humidity">Humidity</span>
        <span className="history-updated-at">
          {lastUpdated ? `Updated ${formatLastUpdated(lastUpdated)}` : "Waiting for data"}
        </span>
      </div>
    </article>
  );
}
