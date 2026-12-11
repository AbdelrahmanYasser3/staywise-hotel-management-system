import { useEffect } from 'react'
import EntityForm from './EntityForm.jsx'

export default function FormModal({
  title,
  fields,
  initialValues,
  submitLabel,
  busy,
  error,
  onSubmit,
  onClose,
}) {
  useEffect(() => {
    function onKeyDown(event) {
      if (event.key === 'Escape' && !busy) onClose()
    }
    window.addEventListener('keydown', onKeyDown)
    return () => window.removeEventListener('keydown', onKeyDown)
  }, [busy, onClose])

  return (
    <div className="modal-backdrop-custom" role="presentation" onMouseDown={(event) => {
      if (event.target === event.currentTarget && !busy) onClose()
    }}>
      <section className="modal-card" role="dialog" aria-modal="true" aria-labelledby="form-modal-title">
        <div className="modal-card-header">
          <div>
            <div className="eyebrow">Record details</div>
            <h2 id="form-modal-title">{title}</h2>
          </div>
          <button type="button" className="btn-close" aria-label="Close dialog" disabled={busy} onClick={onClose} />
        </div>
        <div className="modal-card-body">
          {error && <div className="alert alert-danger">{error}</div>}
          <EntityForm
            fields={fields}
            initialValues={initialValues}
            onSubmit={onSubmit}
            submitLabel={submitLabel}
            busy={busy}
          />
        </div>
      </section>
    </div>
  )
}
