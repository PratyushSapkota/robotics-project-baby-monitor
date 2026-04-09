export function CameraStatusCard({ connectionState, joined, cameraState }) {
  const cameraOnline = cameraState.camera === 'online'
  const socketReady = connectionState === 'connected' && joined
  const showStreaming = cameraState.isStreaming

  return (
    <article className="dashboard-card status-card">
      <div className="card-header">
        <h2 className="card-title">Camera status</h2>
      </div>

      <div className="card-stack">
        <div className="status-hero">
          <span className={`status-orb ${cameraOnline ? 'online' : 'offline'}`} />
          <strong>{cameraOnline ? 'Online' : 'Offline'}</strong>
        </div>

        <div className="metric-grid compact">
          <div className="metric-tile compact">
            <span className="metric-label">Socket</span>
            <span className="metric-value">{socketReady ? 'Ready' : 'Waiting'}</span>
          </div>
          <div className="metric-tile compact">
            <span className="metric-label">Link</span>
            <span className="metric-value">{cameraState.isConnected ? 'Live' : 'Down'}</span>
          </div>
        </div>

        {showStreaming ? <div className="mini-badge success">Streaming</div> : null}
      </div>
    </article>
  )
}
