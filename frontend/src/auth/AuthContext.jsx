import { createContext, useCallback, useContext, useEffect, useMemo, useState } from 'react'
import { api, SESSION_KEY } from '../api/client.js'
import { normalizeRole } from './permissions.js'

const AuthContext = createContext(null)

function readSession() {
  try {
    const stored = JSON.parse(localStorage.getItem(SESSION_KEY) || 'null')
    if (!stored?.token || !stored?.user || stored.expiresAt <= Date.now()) {
      localStorage.removeItem(SESSION_KEY)
      return null
    }
    return stored
  } catch {
    localStorage.removeItem(SESSION_KEY)
    return null
  }
}

export function AuthProvider({ children }) {
  const [session, setSession] = useState(readSession)

  const logout = useCallback(() => {
    localStorage.removeItem(SESSION_KEY)
    setSession(null)
  }, [])

  const login = useCallback(async (credentials) => {
    const response = await api.post('/auth/login', credentials)
    const data = response.data
    if (!data?.access_token || !data?.user || !Number.isFinite(data.expires_in)) {
      throw new Error('The API returned an unexpected login response.')
    }

    const nextSession = {
      token: data.access_token,
      user: { ...data.user, role: normalizeRole(data.user.role) },
      expiresAt: Date.now() + data.expires_in * 1000,
    }
    localStorage.setItem(SESSION_KEY, JSON.stringify(nextSession))
    setSession(nextSession)
    return nextSession
  }, [])

  useEffect(() => {
    const handleUnauthorized = () => logout()
    const handleStorage = (event) => {
      if (event.key === SESSION_KEY && !event.newValue) {
        setSession(null)
      }
    }
    window.addEventListener('hotel:unauthorized', handleUnauthorized)
    window.addEventListener('storage', handleStorage)
    return () => {
      window.removeEventListener('hotel:unauthorized', handleUnauthorized)
      window.removeEventListener('storage', handleStorage)
    }
  }, [logout])

  useEffect(() => {
    if (!session) return undefined
    const delay = Math.max(0, session.expiresAt - Date.now())
    const timer = window.setTimeout(logout, delay)
    return () => window.clearTimeout(timer)
  }, [session, logout])

  const value = useMemo(
    () => ({ session, user: session?.user ?? null, login, logout }),
    [session, login, logout],
  )

  return <AuthContext.Provider value={value}>{children}</AuthContext.Provider>
}

export function useAuth() {
  const value = useContext(AuthContext)
  if (!value) {
    throw new Error('useAuth must be used within AuthProvider.')
  }
  return value
}
