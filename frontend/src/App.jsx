import { BrowserRouter, Navigate, Route, Routes } from 'react-router-dom'
import { AuthProvider } from './auth/AuthContext.jsx'
import ProtectedRoute from './auth/ProtectedRoute.jsx'
import GlobalAlerts from './components/GlobalAlerts.jsx'
import ProtectedLayout from './layout/ProtectedLayout.jsx'
import DashboardPage from './pages/DashboardPage.jsx'
import LoginPage from './pages/LoginPage.jsx'
import ProfilePage from './pages/ProfilePage.jsx'
import {
  GuestsPage,
  HotelsPage,
  PaymentsPage,
  ReservationsPage,
  RoomsPage,
} from './pages/ResourcePages.jsx'

function NotFoundPage() {
  return (
    <div className="not-found surface-card">
      <div className="eyebrow">PAGE NOT FOUND</div>
      <h1>We couldn't find that page.</h1>
      <p>The address may have changed, or the page may no longer be available.</p>
      <a href="/" className="btn btn-primary">Return to overview</a>
    </div>
  )
}

export default function App() {
  return (
    <BrowserRouter>
      <AuthProvider>
        <GlobalAlerts />
        <Routes>
          <Route path="/login" element={<LoginPage />} />
          <Route element={<ProtectedRoute />}>
            <Route element={<ProtectedLayout />}>
              <Route index element={<DashboardPage />} />
              <Route path="hotels" element={<HotelsPage />} />
              <Route path="rooms" element={<RoomsPage />} />
              <Route path="guests" element={<GuestsPage />} />
              <Route path="reservations" element={<ReservationsPage />} />
              <Route path="payments" element={<PaymentsPage />} />
              <Route path="profile" element={<ProfilePage />} />
              <Route path="*" element={<NotFoundPage />} />
            </Route>
          </Route>
          <Route path="*" element={<Navigate to="/" replace />} />
        </Routes>
      </AuthProvider>
    </BrowserRouter>
  )
}
