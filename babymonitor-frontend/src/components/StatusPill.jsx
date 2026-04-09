const KIND_TO_CLASS = {
  connected: 'connected',
  connecting: 'connecting',
  reconnecting: 'connecting',
  disconnected: 'disconnected',
  error: 'error',
  online: 'online',
  offline: 'offline',
  streaming: 'online',
  idle: 'offline',
}

export function StatusPill({ kind, children }) {
  const className = KIND_TO_CLASS[kind] ?? 'offline'

  return <span className={`status-pill ${className}`}>{children}</span>
}
