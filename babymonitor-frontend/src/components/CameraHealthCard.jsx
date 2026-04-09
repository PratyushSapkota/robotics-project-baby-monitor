function formatMemory(memoryStatus) {
  if (typeof memoryStatus !== 'number' || Number.isNaN(memoryStatus)) {
    return 'Unknown'
  }

  if (memoryStatus >= 1024 * 1024) {
    return `${(memoryStatus / (1024 * 1024)).toFixed(2)} MB free`
  }

  if (memoryStatus >= 1024) {
    return `${Math.round(memoryStatus / 1024)} KB free`
  }

  return `${memoryStatus} B free`
}

function getHealthSummary(cameraState) {
  if (cameraState.camera !== 'online') {
    return 'Offline'
  }

  if (!cameraState.isConnected) {
    return 'Limited'
  }

  if (cameraState.isStreaming) {
    return 'Streaming'
  }

  return 'Ready'
}

function CameraHealthContent({ cameraState }) {
  return (
    <div className="card-stack">
      <div className="health-summary compact">
        <strong>{getHealthSummary(cameraState)}</strong>
      </div>

      <div className="metric-grid compact">
        <div className="metric-tile compact">
          <span className="metric-label">Memory</span>
          <span className="metric-value">{formatMemory(cameraState.memoryStatus)}</span>
        </div>
        <div className="metric-tile compact">
          <span className="metric-label">Device</span>
          <span className="metric-value">{cameraState.deviceId ?? 'Pending'}</span>
        </div>
      </div>
    </div>
  )
}

export function CameraHealthCard({ cameraState, framed = true }) {
  if (!framed) {
    return (
      <section className="config-section">
        <div className="config-section-header">
          <h3 className="card-title">Camera health</h3>
        </div>

        <CameraHealthContent cameraState={cameraState} />
      </section>
    )
  }

  return (
    <article className="dashboard-card health-card">
      <div className="card-header">
        <h2 className="card-title">Camera health</h2>
      </div>

      <CameraHealthContent cameraState={cameraState} />
    </article>
  )
}
