function LedSwitch({ label, accentClass, checked, disabled, onToggle }) {
  return (
    <div className="led-row">
      <div className="led-copy">
        <span className={`led-dot ${accentClass}`} />
        <strong>{label}</strong>
      </div>

      <button
        type="button"
        className={`toggle-button ${checked ? 'enabled' : ''}`}
        role="switch"
        aria-checked={checked}
        aria-label={`Toggle ${label}`}
        onClick={onToggle}
        disabled={disabled}
      >
        <span className="toggle-thumb" />
      </button>
    </div>
  )
}

function RgbSlider({ label, value, disabled, onPreview, onCommit }) {
  return (
    <label className="rgb-slider-row">
      <span className="rgb-slider-label">{label}</span>
      <input
        type="range"
        min="0"
        max="255"
        value={value}
        onChange={onPreview}
        onPointerUp={onCommit}
        onKeyUp={onCommit}
        onBlur={onCommit}
        disabled={disabled}
      />
      <span className="rgb-slider-value">{value}</span>
    </label>
  );
}

export function LedControlCard({
  canToggle,
  redEnabled,
  redValue,
  greenValue,
  blueValue,
  onToggleRed,
  onRgbPreview,
  onRgbCommit,
  showRedSwitch = true,
  showRgbControls = true,
  framed = true,
}) {
  const content = (
    <div className="card-stack">
      {showRedSwitch ? (
        <LedSwitch
          label="Room Light"
          accentClass="red"
          checked={redEnabled}
          disabled={!canToggle}
          onToggle={onToggleRed}
        />
      ) : null}

      {showRgbControls ? (
        <div className="rgb-control-group">
          <div className="led-copy rgb-control-heading">
            <span className="led-dot rgb" />
            <strong>RGB</strong>
          </div>
          <RgbSlider
            label="R"
            value={redValue}
            disabled={!canToggle}
            onPreview={(event) => onRgbPreview("red", event.target.value)}
            onCommit={(event) => onRgbCommit("red", event.target.value)}
          />
          <RgbSlider
            label="G"
            value={greenValue}
            disabled={!canToggle}
            onPreview={(event) => onRgbPreview("green", event.target.value)}
            onCommit={(event) => onRgbCommit("green", event.target.value)}
          />
          <RgbSlider
            label="B"
            value={blueValue}
            disabled={!canToggle}
            onPreview={(event) => onRgbPreview("blue", event.target.value)}
            onCommit={(event) => onRgbCommit("blue", event.target.value)}
          />
        </div>
      ) : null}
    </div>
  )

  if (!framed) {
    return (
      <section className="config-section">
        <div className="config-section-header">
          <h3 className="card-title">RGB LED</h3>
        </div>

        {content}
      </section>
    )
  }

  return (
    <article className="dashboard-card led-card">
      <div className="card-header">
        <h2 className="card-title">LED control</h2>
      </div>

      {content}
    </article>
  )
}
