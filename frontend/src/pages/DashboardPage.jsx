import { useEffect, useState } from 'react'
import { Link } from 'react-router-dom'
import { api, getApiError } from '../api/client.js'
import { canRead } from '../auth/permissions.js'
import { useAuth } from '../auth/AuthContext.jsx'
import AlertMessage from '../components/AlertMessage.jsx'
import DataTable from '../components/DataTable.jsx'
import LoadingState from '../components/LoadingState.jsx'
import PageHeader from '../components/PageHeader.jsx'

const cards = [
  { resource: 'hotels', title: 'Hotels', id: 'hotel_id', path: '/hotels', note: 'Assigned property' },
  { resource: 'rooms', title: 'Rooms', id: 'room_id', path: '/rooms', note: 'Across all statuses' },
  { resource: 'guests', title: 'Guests', id: 'guest_id', path: '/guests', note: 'Guest profiles' },
  { resource: 'reservations', title: 'Reservations', id: 'reservation_id', path: '/reservations', note: 'Bookings on record' },
  { resource: 'payments', title: 'Payments', id: 'payment_id', path: '/payments', note: 'Payment records' },
]

function formatDate(value) {
  if (!value) return '—'
  return new Intl.DateTimeFormat(undefined, { dateStyle: 'medium' }).format(new Date(`${value}T00:00:00`))
}

export default function DashboardPage() {
  const { user } = useAuth()
  const [collections, setCollections] = useState({})
  const [loading, setLoading] = useState(true)
  const [error, setError] = useState('')

  useEffect(() => {
    let active = true
    const visibleCards = cards.filter((card) => canRead(user?.role, card.resource))
    Promise.all(visibleCards.map(async (card) => {
      try {
        const response = await api.get(`/${card.resource}`)
        if (!Array.isArray(response.data)) {
          throw new Error(`The API returned an unexpected ${card.resource} collection.`)
        }
        return [card.resource, response.data, null]
      } catch (requestError) {
        return [card.resource, null, getApiError(requestError)]
      }
    })).then((results) => {
      if (!active) return
      const next = {}
      const errors = []
      for (const [resource, data, message] of results) {
        next[resource] = data
        if (message) errors.push(message)
      }
      setCollections(next)
      if (errors.length) setError(errors[0])
      setLoading(false)
    })
    return () => { active = false }
  }, [user?.role])

  const reservationRows = (collections.reservations || []).slice(0, 5)
  const columns = [
    { key: 'reservation_id', label: 'Reservation' },
    { key: 'check_in_date', label: 'Check-in', render: formatDate },
    { key: 'check_out_date', label: 'Check-out', render: formatDate },
    { key: 'num_guests', label: 'Guests' },
    { key: 'status', label: 'Status', render: (value) => <span className="status-pill">{value || '—'}</span> },
  ]

  return (
    <>
      <PageHeader
        eyebrow="YOUR HOTEL AT A GLANCE"
        title="Good day"
        description="A clear view of your hotel's operations, all in one place."
      />
      {error && (
        <AlertMessage type="warning" className="mb-4">
          Some dashboard information is unavailable: {error}
        </AlertMessage>
      )}
      {loading ? (
        <LoadingState label="Loading your hotel overview…" />
      ) : (
        <>
          <div className="dashboard-welcome">
            <div>
              <span className="welcome-label">CURRENT WORKSPACE</span>
              <h2>{collections.hotels?.[0]?.hotel_name || 'Hotel operations'}</h2>
              <p>
                {collections.hotels?.[0]
                  ? `${collections.hotels[0].city}, ${collections.hotels[0].country}`
                  : `Signed in as ${user?.role || 'employee'}`}
              </p>
            </div>
            <div className="welcome-badge">
              <span>EMPLOYEE</span>
              <strong>#{user?.employee_id ?? '—'}</strong>
            </div>
          </div>

          <div className="row g-3 dashboard-stat-grid">
            {cards.filter((card) => canRead(user?.role, card.resource)).map((card) => (
              <div className="col-6 col-xl" key={card.resource}>
                <Link to={card.path} className="stat-card">
                  <div className="stat-card-top">
                    <span>{card.title}</span>
                    <span className={`stat-icon stat-icon-${card.resource}`}>{card.title.charAt(0)}</span>
                  </div>
                  <strong className="stat-value">
                    {collections[card.resource] === null ? '—' : (collections[card.resource]?.length ?? 0)}
                  </strong>
                  <span className="stat-note">{card.note}</span>
                </Link>
              </div>
            ))}
          </div>

          <section className="surface-card dashboard-table-card">
            <div className="section-heading">
              <div>
                <div className="eyebrow">RECENT ACTIVITY</div>
                <h2>Recent reservations</h2>
              </div>
              {canRead(user?.role, 'reservations') && (
                <Link to="/reservations" className="text-link">View reservations <span aria-hidden="true">→</span></Link>
              )}
            </div>
            {canRead(user?.role, 'reservations') ? (
              <DataTable
                columns={columns}
                rows={reservationRows}
                rowKey="reservation_id"
                emptyMessage="No reservations found"
              />
            ) : (
              <p className="text-secondary mb-0">Your current role does not have reservation access.</p>
            )}
          </section>
          <div className="dashboard-footnote">
            Counts reflect the data available to your employee role through the hotel API.
          </div>
        </>
      )}
    </>
  )
}
