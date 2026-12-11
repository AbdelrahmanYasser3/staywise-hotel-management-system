import axios from 'axios'

export const SESSION_KEY = 'hotel-management-session'

const configuredBaseUrl = import.meta.env.VITE_API_BASE_URL || '/api'

export const api = axios.create({
  baseURL: configuredBaseUrl.replace(/\/+$/, ''),
  headers: {
    Accept: 'application/json',
    'Content-Type': 'application/json',
  },
})

api.interceptors.request.use((config) => {
  try {
    const stored = JSON.parse(localStorage.getItem(SESSION_KEY) || 'null')
    if (stored?.token) {
      config.headers.Authorization = `Bearer ${stored.token}`
    }
  } catch {
    localStorage.removeItem(SESSION_KEY)
  }
  return config
})

api.interceptors.response.use(
  (response) => response,
  (error) => {
    const status = error.response?.status
    const isLoginRequest = error.config?.url?.includes('/auth/login')

    if (status === 401 && !isLoginRequest) {
      localStorage.removeItem(SESSION_KEY)
      window.dispatchEvent(new Event('hotel:unauthorized'))
    }

    if (status === 403) {
      const message =
        error.response?.data?.error?.message ||
        'Your role does not have permission to complete this action.'
      window.dispatchEvent(new CustomEvent('hotel:forbidden', { detail: message }))
    }

    return Promise.reject(error)
  },
)

export function getApiError(error) {
  return (
    error.response?.data?.error?.message ||
    error.response?.data?.message ||
    error.message ||
    'The request could not be completed.'
  )
}
