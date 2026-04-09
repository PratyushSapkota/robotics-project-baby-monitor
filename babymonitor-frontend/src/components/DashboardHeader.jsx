function SettingsIcon() {
  return (
    <svg viewBox="0 0 24 24" aria-hidden="true" className="settings-icon">
      <path
        d="M12 8.75a3.25 3.25 0 1 0 0 6.5a3.25 3.25 0 0 0 0-6.5Zm8.02 2.56l-1.41-.24a6.94 6.94 0 0 0-.54-1.3l.83-1.18a.85.85 0 0 0-.08-1.09l-1.32-1.32a.85.85 0 0 0-1.09-.08l-1.18.83a6.94 6.94 0 0 0-1.3-.54l-.24-1.41a.84.84 0 0 0-.83-.7h-1.87a.84.84 0 0 0-.83.7l-.24 1.41a6.94 6.94 0 0 0-1.3.54l-1.18-.83a.85.85 0 0 0-1.09.08L5.16 7.5a.85.85 0 0 0-.08 1.09l.83 1.18c-.23.42-.41.86-.54 1.3l-1.41.24a.84.84 0 0 0-.7.83v1.87c0 .41.29.76.7.83l1.41.24c.13.44.31.88.54 1.3l-.83 1.18a.85.85 0 0 0 .08 1.09l1.32 1.32c.3.3.77.33 1.09.08l1.18-.83c.42.23.86.41 1.3.54l.24 1.41c.07.41.42.7.83.7h1.87c.41 0 .76-.29.83-.7l.24-1.41c.44-.13.88-.31 1.3-.54l1.18.83c.32.25.79.22 1.09-.08l1.32-1.32a.85.85 0 0 0 .08-1.09l-.83-1.18c.23-.42.41-.86.54-1.3l1.41-.24c.41-.07.7-.42.7-.83v-1.87a.84.84 0 0 0-.7-.83Z"
        fill="currentColor"
      />
    </svg>
  )
}

export function DashboardHeader({ connectionState, error, onOpenConfig }) {
  const backendConnected = connectionState === 'connected'
  const statusText = error || (!backendConnected ? connectionState : null)

  return (
    <header className="app-header">
      <div className="header-copy">
        <h1 className="app-title">Baby monitor</h1>
      </div>

      <div className="header-actions" aria-label="Viewer summary">
        <div className="backend-status-copy">
          <span className={`backend-status-dot ${backendConnected ? 'connected' : 'disconnected'}`} />
          <div>
            <strong>{backendConnected ? 'Connected to backend' : 'Not connected to backend'}</strong>
            {statusText ? <span>{statusText}</span> : null}
          </div>
        </div>

        <button
          type="button"
          className="settings-button"
          onClick={onOpenConfig}
          aria-label="Open configuration"
        >
          <SettingsIcon />
        </button>
      </div>
    </header>
  )
}
