import { NavLink } from 'react-router-dom'
import { canRead } from '../auth/permissions.js'

const navigation = [
  { label: 'Overview', path: '/', mark: 'O' },
  { label: 'Hotels', path: '/hotels', resource: 'hotels', mark: 'H' },
  { label: 'Rooms', path: '/rooms', resource: 'rooms', mark: 'R' },
  { label: 'Guests', path: '/guests', resource: 'guests', mark: 'G' },
  { label: 'Reservations', path: '/reservations', resource: 'reservations', mark: 'B' },
  { label: 'Payments', path: '/payments', resource: 'payments', mark: '$' },
]

export default function Sidebar({ role, open, onNavigate }) {
  return (
    <aside className={`app-sidebar ${open ? 'is-open' : ''}`}>
      <NavLink to="/" className="brand-lockup" onClick={onNavigate}>
        <span className="brand-mark">S</span>
        <span>
          <strong>Staywise</strong>
          <small>HOTEL OPERATIONS</small>
        </span>
      </NavLink>

      <div className="sidebar-section-label">WORKSPACE</div>
      <nav className="sidebar-nav" aria-label="Main navigation">
        {navigation
          .filter((item) => !item.resource || canRead(role, item.resource))
          .map((item) => (
            <NavLink
              key={item.path}
              to={item.path}
              end={item.path === '/'}
              className={({ isActive }) => `sidebar-link${isActive ? ' active' : ''}`}
              onClick={onNavigate}
            >
              <span className="nav-mark" aria-hidden="true">{item.mark}</span>
              <span>{item.label}</span>
            </NavLink>
          ))}
      </nav>

      <div className="sidebar-bottom">
        <div className="sidebar-bottom-icon">i</div>
        <div>
          <strong>Need a hand?</strong>
          <span>Check your API setup and access.</span>
        </div>
      </div>
    </aside>
  )
}
