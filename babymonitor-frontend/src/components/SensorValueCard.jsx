export function SensorValueCard({ title, data, className = "" }) {
  return (
    <article className={`dashboard-card ${className}`.trim()}>
      <div className="card-header">
        <h2 className="card-title">{title}</h2>
      </div>

      <div className="card-stack">
        {data.map((packet) => (
          <div key={packet.title}>
            <h3>{packet.title}</h3>
            <span>{packet.value}</span>
          </div>
        ))}
      </div>
    </article>
  );
}
