import { useState } from 'react'
import { submitIfValid } from '../utils/formValidation.js'

export default function EntityForm({ fields, initialValues = {}, onSubmit, submitLabel, busy }) {
  const [validationError, setValidationError] = useState('')

  function handleSubmit(event) {
    event.preventDefault()
    const formData = new FormData(event.currentTarget)
    const values = {}

    for (const field of fields) {
      if (field.type === 'checkbox') {
        values[field.name] = formData.has(field.name)
      } else {
        const value = formData.get(field.name)
        values[field.name] = field.type === 'number' && value !== '' ? Number(value) : value
      }
    }
    const result = submitIfValid(fields, values, onSubmit)
    setValidationError(result.error)
  }

  return (
    <form onSubmit={handleSubmit} onChange={() => setValidationError('')}>
      <div className="row g-3">
        {fields.map((field) => {
          const value = initialValues[field.name]
          const inputId = `field-${field.name}`
          const width = field.wide ? 'col-12' : 'col-md-6'

          if (field.type === 'checkbox') {
            return (
              <div className={`${width} form-field`} key={field.name}>
                <div className="form-check form-switch pt-2">
                  <input
                    className="form-check-input"
                    id={inputId}
                    name={field.name}
                    type="checkbox"
                    defaultChecked={value ?? field.defaultChecked ?? false}
                  />
                  <label className="form-check-label" htmlFor={inputId}>{field.label}</label>
                </div>
                {field.help && <div className="form-text">{field.help}</div>}
              </div>
            )
          }

          return (
            <div className={`${width} form-field`} key={field.name}>
              <label className="form-label" htmlFor={inputId}>{field.label}</label>
              {field.type === 'select' ? (
                <select
                  className="form-select"
                  id={inputId}
                  name={field.name}
                  defaultValue={value ?? field.defaultValue ?? ''}
                  required={field.required}
                >
                  {!field.required && <option value="">Not specified</option>}
                  {field.options.map((option) => (
                    <option key={option.value} value={option.value}>{option.label}</option>
                  ))}
                </select>
              ) : field.type === 'textarea' ? (
                <textarea
                  className="form-control"
                  id={inputId}
                  name={field.name}
                  rows={field.rows ?? 3}
                  maxLength={field.maxLength}
                  placeholder={field.placeholder}
                  defaultValue={value ?? ''}
                  required={field.required}
                />
              ) : (
                <input
                  className="form-control"
                  id={inputId}
                  name={field.name}
                  type={field.type || 'text'}
                  min={field.min}
                  max={field.max}
                  maxLength={field.maxLength}
                  pattern={field.pattern}
                  inputMode={field.inputMode}
                  step={field.step}
                  placeholder={field.placeholder}
                  defaultValue={value ?? ''}
                  required={field.required}
                />
              )}
              {field.help && <div className="form-text">{field.help}</div>}
            </div>
          )
        })}
      </div>
      {validationError && <div className="alert alert-danger mt-3 mb-0" role="alert">{validationError}</div>}
      <div className="form-actions">
        <button type="submit" className="btn btn-primary" disabled={busy}>
          {busy ? 'Saving…' : submitLabel}
        </button>
      </div>
    </form>
  )
}
