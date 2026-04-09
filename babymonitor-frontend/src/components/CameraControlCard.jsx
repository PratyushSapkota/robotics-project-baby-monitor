function getCameraToggleStateLabel({ wantsView, streamLoading }) {
  if (streamLoading) {
    return "Loading";
  }

  return wantsView ? "On" : "Off";
}

export function CameraControlCard({
  cameraState,
  wantsView,
  streamLoading,
  canToggleStream,
  onToggle,
}) {
  const cameraOnline = cameraState.camera === "online";
  const stateLabel = getCameraToggleStateLabel({ wantsView, streamLoading });

  return (
    <article className="dashboard-card camera-card">
      <div className="card-header">
        <h2 className="card-title">Camera</h2>
      </div>

      <div className="card-stack">
        <div className="status-hero">
          <span className={`status-orb ${cameraOnline ? "online" : "offline"}`} />
          <strong>{cameraOnline ? "Online" : "Offline"}</strong>
        </div>

        <div className="toggle-row">
          <div className="toggle-copy">
            <strong>Live camera feed</strong>
            <span>{stateLabel}</span>
          </div>

          <button
            type="button"
            className={`toggle-button ${wantsView ? "enabled" : ""}`}
            role="switch"
            aria-checked={wantsView}
            aria-label="Toggle live camera feed"
            onClick={() => onToggle(!wantsView)}
            disabled={!canToggleStream}
          >
            <span className="toggle-thumb" />
          </button>
        </div>
      </div>
    </article>
  );
}
