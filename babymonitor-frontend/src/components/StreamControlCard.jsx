export function StreamControlCard({
  connectionState,
  joined,
  wantsView,
  streamLoading,
  canToggleStream,
  cameraState,
  onToggle,
  framed = true,
}) {
  const guardMessage =
    connectionState !== 'connected'
      ? 'Socket'
      : !joined
        ? 'Join'
        : cameraState.camera !== 'online'
          ? 'Offline'
          : null

  const stateLabel = streamLoading ? 'Loading' : wantsView ? 'On' : 'Standby'

  const content = (
    <div className="card-stack">
      <div className="toggle-row">
        <div className="toggle-copy">
          <strong>{stateLabel}</strong>
          <span>{stateLabel}</span>
        </div>

        <button
          type="button"
          className={`toggle-button ${wantsView ? 'enabled' : ''}`}
          role="switch"
          aria-checked={wantsView}
          aria-label="Toggle camera viewing"
          onClick={() => onToggle(!wantsView)}
          disabled={!canToggleStream}
        >
          <span className="toggle-thumb" />
        </button>
      </div>

      {guardMessage ? <div className="helper-note">{guardMessage}</div> : null}
    </div>
  )

  if (!framed) {
    return (
      <section className="config-section">
        <div className="config-section-header">
          <h3 className="card-title">Stream control</h3>
        </div>

        {content}
      </section>
    )
  }

  return (
    <article className="dashboard-card control-card">
      <div className="card-header">
        <h2 className="card-title">Stream control</h2>
      </div>

      {content}
    </article>
  )
}
