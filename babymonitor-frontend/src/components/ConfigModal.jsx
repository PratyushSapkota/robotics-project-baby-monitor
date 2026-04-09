import { useEffect } from "react";
import { CameraHealthCard } from "./CameraHealthCard.jsx";
import { LedControlCard } from "./LedControlCard.jsx";

function getStreamStateLabel({ wantsView, streamLoading }) {
  if (streamLoading) {
    return "Loading";
  }

  return wantsView ? "On" : "Live camera feed";
}

export function ConfigModal({
  cameraState,
  ledCanToggle,
  joined,
  fakeTemperatureEnabled,
  onClose,
  onRgbCommit,
  onRgbPreview,
  onToggleFakeTemperature,
  redValue,
  greenValue,
  blueValue,
  streamLoading,
  viewerDeviceId,
  wantsView,
  connectionState,
}) {
  const guardMessage =
    connectionState !== "connected"
      ? "Socket"
      : !joined
        ? "Join"
        : cameraState.camera !== "online"
          ? "Offline"
          : null;
  const streamStateLabel = getStreamStateLabel({ wantsView, streamLoading });

  useEffect(() => {
    const handleKeyDown = (event) => {
      if (event.key === "Escape") {
        onClose();
      }
    };

    window.addEventListener("keydown", handleKeyDown);
    return () => {
      window.removeEventListener("keydown", handleKeyDown);
    };
  }, [onClose]);

  return (
    <div className="config-modal-backdrop" onClick={onClose} role="presentation">
      <div
        className="config-modal"
        role="dialog"
        aria-modal="true"
        aria-labelledby="config-modal-title"
        onClick={(event) => event.stopPropagation()}
      >
        <div className="config-modal-header">
          <div>
            <p className="config-modal-kicker">Settings</p>
            <h2 id="config-modal-title" className="config-modal-title">
              Configuration
            </h2>
          </div>

          <button
            type="button"
            className="config-close-button"
            onClick={onClose}
            aria-label="Close configuration"
          >
            <span aria-hidden="true">×</span>
          </button>
        </div>

        <div className="config-modal-body">
          <section className="config-section">
            <div className="config-section-header">
              <h3 className="card-title">Viewer</h3>
            </div>

            <div className="metric-tile">
              <span className="metric-label">Viewer ID</span>
              <span className="metric-value">{viewerDeviceId ?? "Pending"}</span>
            </div>
          </section>

          <CameraHealthCard cameraState={cameraState} framed={false} />

          <section className="config-section">
            <div className="config-section-header">
              <h3 className="card-title">Stream status</h3>
            </div>

            <div className="card-stack">
              <div className="metric-tile">
                <span className="metric-label">Live camera feed</span>
                <span className="metric-value">{streamStateLabel}</span>
              </div>

              {guardMessage ? <div className="helper-note">{guardMessage}</div> : null}
            </div>
          </section>

          <section className="config-section">
            <div className="config-section-header">
              <h3 className="card-title">Temperature</h3>
            </div>

            <div className="toggle-row">
              <div className="toggle-copy">
                <strong>Fake temperature values</strong>
                <span>{fakeTemperatureEnabled ? "On" : "Off"}</span>
              </div>

              <button
                type="button"
                className={`toggle-button ${fakeTemperatureEnabled ? "enabled" : ""}`}
                role="switch"
                aria-checked={fakeTemperatureEnabled}
                aria-label="Toggle fake temperature values"
                onClick={onToggleFakeTemperature}
                disabled={!ledCanToggle}
              >
                <span className="toggle-thumb" />
              </button>
            </div>
          </section>

          <LedControlCard
            canToggle={ledCanToggle}
            redValue={redValue}
            greenValue={greenValue}
            blueValue={blueValue}
            onRgbPreview={onRgbPreview}
            onRgbCommit={onRgbCommit}
            showRedSwitch={false}
            showRgbControls
            framed={false}
          />
        </div>
      </div>
    </div>
  );
}
