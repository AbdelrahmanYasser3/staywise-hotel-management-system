import { Link } from 'react-router-dom'
import { useAuth } from '../auth/AuthContext.jsx'

function initials(user) {
  return user?.role?.split(/\s+/).map((part) => part[0]).join('').slice(0, 2).toUpperCase() || 'U'
}

export default function Topbar({ onMenuClick }) {
  const { user, logout } = useAuth()

  return (
    <header className="topbar">
      <button type="button" className="mobile-menu-button" onClick={onMenuClick} aria-label="Open navigation">
        <span /><span /><span />
      </button>
      <div className="topbar-context">
        <span className="topbar-context-label">HOTEL MANAGEMENT SYSTEM</span>
        <span className="connection-indicator"><i /> Workspace</span>
      </div>
      <div className="topbar-user">
        <Link to="/profile" className="user-summary" aria-label="Open profile">
          <span className="user-avatar">{initials(user)}</span>
          <span className="user-meta">
            <strong>{user?.role || 'Employee'}</strong>
            <small>Employee #{user?.employee_id ?? '—'}</small>
          </span>
        </Link>
        <button type="button" className="btn btn-sm btn-outline-secondary sign-out-button" onClick={logout}>
          Sign out
        </button>
      </div>
    </header>
  )
}
