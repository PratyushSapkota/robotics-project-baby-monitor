function getFeedState({
  wantsView,
  streamLoading,
  frameUrl,
  cameraState,
  connectionState,
}) {
  if (connectionState !== 'connected') {
    return {
      title: 'Disconnected',
      description: '',
    }
  }

  if (!wantsView) {
    return {
      title: 'Idle',
      description: '',
    }
  }

  if (streamLoading && cameraState.camera !== 'online') {
    return {
      title: 'Offline',
      description: '',
    }
  }

  if (streamLoading) {
    return {
      title: 'Loading',
      description: '',
    }
  }

  if (!frameUrl) {
    return {
      title: 'No Feed',
      description: '',
    }
  }

  return null
}

export function CameraFeedCard(props) {
  const { frameUrl } = props
  const feedState = getFeedState(props)

  return (
    <article className="dashboard-card feed-card">
      <div className="card-header">
        <div>
          <h2 className="card-title">Camera feed</h2>
        </div>
      </div>

      <div className="feed-shell">
        <div className="feed-stage">
          {frameUrl ? <img src={frameUrl} alt="Live ESP32 camera feed" /> : null}

          {feedState ? (
            <div className="feed-overlay" aria-live="polite">
              <div className="feed-overlay-content">
                {props.streamLoading ? <div className="spinner" aria-hidden="true" /> : null}
                <strong>{feedState.title}</strong>
                {feedState.description ? <p>{feedState.description}</p> : null}
              </div>
            </div>
          ) : null}
        </div>
      </div>
    </article>
  )
}
