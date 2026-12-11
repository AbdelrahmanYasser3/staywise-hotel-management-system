import { useEffect, useState } from 'react'
import AlertMessage from './AlertMessage.jsx'

export default function GlobalAlerts() {
  const [alerts, setAlerts] = useState([])

  useEffect(() => {
    function showForbidden(event) {
      const id = Date.now()
      setAlerts((current) => [...current, { id, message: event.detail }])
    }
    window.addEventListener('hotel:forbidden', showForbidden)
    return () => window.removeEventListener('hotel:forbidden', showForbidden)
  }, [])

  function dismiss(id) {
    setAlerts((current) => current.filter((alert) => alert.id !== id))
  }

  return (
    <div className="global-alerts" aria-live="polite">
      {alerts.map((alert) => (
        <AlertMessage key={alert.id} type="warning" onClose={() => dismiss(alert.id)}>
          {alert.message}
        </AlertMessage>
      ))}
    </div>
  )
}
