import { useState } from 'react'
import { Navigate, useLocation, useNavigate } from 'react-router-dom'
import { useAuth } from '../auth/AuthContext.jsx'
import { getApiError } from '../api/client.js'
import AlertMessage from '../components/AlertMessage.jsx'

export default function LoginPage() {
  const { session, login } = useAuth()
  const navigate = useNavigate()
  const location = useLocation()
  const [busy, setBusy] = useState(false)
  const [error, setError] = useState('')

  if (session) return <Navigate to="/" replace />

  async function submit(event) {
    event.preventDefault()
    setBusy(true)
    setError('')
    const formData = new FormData(event.currentTarget)
    try {
      await login({
        email: formData.get('email'),
        password: formData.get('password'),
      })
      navigate(location.state?.from?.pathname || '/', { replace: true })
    } catch (requestError) {
      setError(getApiError(requestError))
    } finally {
      setBusy(false)
    }
  }

  return (
    <main className="login-screen">
      <section className="login-brand-panel">
        <div className="login-brand">
          <span className="brand-mark">S</span>
          <span><strong>Staywise</strong><small>HOTEL OPERATIONS</small></span>
        </div>
        <div className="login-message">
          <div className="eyebrow">YOUR PROPERTY, IN SYNC</div>
          <h1>Hospitality runs better when everything is in its place.</h1>
          <p>One clear workspace for the people and details that make every stay feel effortless.</p>
        </div>
        <div className="login-brand-footer">A calmer way to manage every stay.</div>
      </section>

      <section className="login-form-panel">
        <div className="login-form-wrap">
          <div className="eyebrow">WELCOME BACK</div>
          <h2>Sign in to your workspace</h2>
          <p className="login-subtitle">Use your provisioned employee account to continue.</p>
          {error && <AlertMessage type="danger">{error}</AlertMessage>}
          <form onSubmit={submit}>
            <div className="mb-3">
              <label className="form-label" htmlFor="email">Employee email</label>
              <input
                className="form-control form-control-lg"
                id="email"
                name="email"
                type="email"
                autoComplete="username"
                placeholder="name@hotel.com"
                required
              />
            </div>
            <div className="mb-4">
              <label className="form-label" htmlFor="password">Password</label>
              <input
                className="form-control form-control-lg"
                id="password"
                name="password"
                type="password"
                autoComplete="current-password"
                placeholder="Enter your password"
                required
              />
            </div>
            <button type="submit" className="btn btn-primary btn-lg w-100" disabled={busy}>
              {busy ? 'Signing in…' : 'Sign in'}
            </button>
          </form>
          <div className="login-note">
            <span className="login-note-icon">i</span>
            <span>Access is provided by your hotel administrator. No default accounts are created.</span>
          </div>
          <div className="login-copyright">© {new Date().getFullYear()} Staywise · Hotel Management System</div>
        </div>
      </section>
    </main>
  )
}
