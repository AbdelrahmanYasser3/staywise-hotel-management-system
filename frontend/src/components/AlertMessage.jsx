export default function AlertMessage({ type = 'info', children, onClose, className = '' }) {
  if (!children) return null
  return (
    <div
      className={`alert alert-${type} d-flex align-items-start justify-content-between gap-3 ${className}`}
      role="alert"
    >
      <span>{children}</span>
      {onClose && (
        <button
          type="button"
          className="btn-close"
          aria-label="Dismiss alert"
          onClick={onClose}
        />
      )}
    </div>
  )
}
