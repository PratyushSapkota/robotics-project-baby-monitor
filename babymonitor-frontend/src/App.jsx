import "./App.css";
import { useState } from "react";
import { DashboardHeader } from "./components/DashboardHeader.jsx";
import { CameraControlCard } from "./components/CameraControlCard.jsx";
import { CameraFeedCard } from "./components/CameraFeedCard.jsx";
import { LedControlCard } from "./components/LedControlCard.jsx";
import { ConfigModal } from "./components/ConfigModal.jsx";
import { TemperatureHistoryCard } from "./components/TemperatureHistoryCard.jsx";
import { useLedControl } from "./hooks/useLedControl.js";
import { useViewerSocket } from "./hooks/useViewerSocket.js";
import { SensorValueCard } from "./components/SensorValueCard.jsx";

function App() {
  const [isConfigOpen, setIsConfigOpen] = useState(false);
  const viewer = useViewerSocket();
  const ledControl = useLedControl({
    canSend: viewer.viewerReady,
    remoteRedEnabled: viewer.redLedEnabled,
    sendMessage: viewer.sendControlMessage,
  });

  return (
    <main className="app-shell">
      <DashboardHeader
        connectionState={viewer.connectionState}
        error={viewer.error}
        onOpenConfig={() => setIsConfigOpen(true)}
      />

      <section className="dashboard-grid" aria-label="Camera viewer dashboard">
        <CameraControlCard
          cameraState={viewer.cameraState}
          wantsView={viewer.wantsView}
          streamLoading={viewer.streamLoading}
          canToggleStream={viewer.canToggleStream}
          onToggle={viewer.setViewEnabled}
        />

        <LedControlCard
          canToggle={ledControl.canToggle}
          redEnabled={ledControl.redEnabled}
          onToggleRed={ledControl.toggleRed}
          showRgbControls={false}
        />

        <SensorValueCard
          className="sensor-card"
          title={"Sensor Values"}
          data={[
            {
              title: "Temperature",
              value:
                viewer.sensorValues.temperature !== null
                  ? `${viewer.sensorValues.temperature.toFixed(2)} C`
                  : "--",
            },
            {
              title: "Humidity",
              value:
                viewer.sensorValues.humidity !== null
                  ? `${viewer.sensorValues.humidity.toFixed(2)} %`
                  : "--",
            },
          ]}
        />

        <TemperatureHistoryCard />

        <CameraFeedCard
          wantsView={viewer.wantsView}
          streamLoading={viewer.streamLoading}
          frameUrl={viewer.frameUrl}
          cameraState={viewer.cameraState}
          connectionState={viewer.connectionState}
        />
      </section>

      {isConfigOpen ? (
        <ConfigModal
          cameraState={viewer.cameraState}
          connectionState={viewer.connectionState}
          fakeTemperatureEnabled={ledControl.fakeTemperatureEnabled}
          joined={viewer.joined}
          ledCanToggle={ledControl.canToggle}
          onClose={() => setIsConfigOpen(false)}
          onRgbCommit={ledControl.commitRgb}
          onRgbPreview={ledControl.setRgbValue}
          onToggleFakeTemperature={ledControl.toggleFakeTemperature}
          redValue={ledControl.redValue}
          greenValue={ledControl.greenValue}
          blueValue={ledControl.blueValue}
          streamLoading={viewer.streamLoading}
          viewerDeviceId={viewer.viewerDeviceId}
          wantsView={viewer.wantsView}
        />
      ) : null}
    </main>
  );
}

export default App;
