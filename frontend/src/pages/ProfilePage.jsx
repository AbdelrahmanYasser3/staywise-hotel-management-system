import { useAuth } from '../auth/AuthContext.jsx'
import PageHeader from '../components/PageHeader.jsx'

export default function ProfilePage() {
  const { user, session } = useAuth()
  const expiresAt = session?.expiresAt
    ? new Intl.DateTimeFormat(undefined, { dateStyle: 'medium', timeStyle: 'short' }).format(session.expiresAt)
    : '—'

  return (
    <>
      <PageHeader
        eyebrow="ACCOUNT"
        title="Profile"
        description="Your current authenticated employee session."
      />
      <section className="surface-card profile-card">
        <div className="profile-identity">
          <span className="profile-avatar">{user?.role?.charAt(0) || 'U'}</span>
          <div>
            <div className="eyebrow">SIGNED-IN EMPLOYEE</div>
            <h2>Employee #{user?.employee_id ?? '—'}</h2>
            <span className="status-pill">{user?.role || 'Unknown role'}</span>
          </div>
        </div>
        <dl className="profile-details">
          <div><dt>Employee ID</dt><dd>{user?.employee_id ?? '—'}</dd></div>
          <div><dt>Assigned hotel ID</dt><dd>{user?.hotel_id ?? '—'}</dd></div>
          <div><dt>Role</dt><dd>{user?.role || '—'}</dd></div>
          <div><dt>Session expires</dt><dd>{expiresAt}</dd></div>
        </dl>
        <p className="profile-footnote">
          The backend does not currently expose an employee profile endpoint. These details come from the login response and active session.
        </p>
      </section>
    </>
  )
}
