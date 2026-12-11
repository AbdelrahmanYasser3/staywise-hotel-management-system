import { useState } from 'react'
import { Outlet } from 'react-router-dom'
import Sidebar from './Sidebar.jsx'
import Topbar from './Topbar.jsx'
import { useAuth } from '../auth/AuthContext.jsx'

export default function ProtectedLayout() {
  const [mobileOpen, setMobileOpen] = useState(false)
  const { user } = useAuth()

  return (
    <div className="app-shell">
      {mobileOpen && (
        <button
          type="button"
          className="sidebar-scrim"
          aria-label="Close navigation"
          onClick={() => setMobileOpen(false)}
        />
      )}
      <Sidebar role={user?.role} open={mobileOpen} onNavigate={() => setMobileOpen(false)} />
      <div className="app-main">
        <Topbar onMenuClick={() => setMobileOpen((open) => !open)} />
        <main className="workspace-content">
          <Outlet />
        </main>
        <footer className="app-footer">
          <span>Staywise Hotel Management</span>
          <span>Operational data is provided by your hotel API.</span>
        </footer>
      </div>
    </div>
  )
}
