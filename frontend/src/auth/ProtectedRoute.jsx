import { Navigate, Outlet } from 'react-router-dom'
import { useAuth } from './AuthContext.jsx'
import LoadingState from '../components/LoadingState.jsx'

export default function ProtectedRoute() {
  const { session } = useAuth()
  if (session === undefined) return <LoadingState label="Checking your session…" />
  return session ? <Outlet /> : <Navigate to="/login" replace />
}
