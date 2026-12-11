import { useCallback, useEffect, useMemo, useState } from 'react'
import { api, getApiError } from '../api/client.js'
import { can } from '../auth/permissions.js'
import { useAuth } from '../auth/AuthContext.jsx'
import AlertMessage from '../components/AlertMessage.jsx'
import DataTable from '../components/DataTable.jsx'
import FormModal from '../components/FormModal.jsx'
import LoadingState from '../components/LoadingState.jsx'
import PageHeader from '../components/PageHeader.jsx'
import Pagination from '../components/Pagination.jsx'
import {
  validateAssignedGuests,
  validateCheckoutDate,
  validateHotelCode,
  validatePaymentAmount,
} from '../utils/formValidation.js'

const statusOptions = (values) => values.map((value) => ({ value, label: value }))

const hotelFields = [
  { name: 'hotel_code', label: 'Hotel code', required: true, maxLength: 20, validate: validateHotelCode },
  { name: 'hotel_name', label: 'Hotel name', required: true, maxLength: 120 },
  { name: 'city', label: 'City', required: true, maxLength: 80 },
  { name: 'country', label: 'Country', required: true, maxLength: 80 },
  { name: 'phone', label: 'Phone', maxLength: 20 },
  { name: 'email', label: 'Email', type: 'email', maxLength: 100 },
  { name: 'address', label: 'Address', type: 'textarea', wide: true, required: true, maxLength: 2000 },
  { name: 'is_active', label: 'Hotel is active', type: 'checkbox', help: 'Inactive hotels cannot use operational endpoints.' },
]

const roomFields = [
  { name: 'room_number', label: 'Room number', required: true, maxLength: 10 },
  { name: 'floor', label: 'Floor', type: 'number', min: 0, required: true },
  { name: 'room_type_id', label: 'Room type ID', type: 'number', min: 1, required: true, help: 'The API does not expose a room-type lookup.' },
  { name: 'operational_status', label: 'Operational status', type: 'select', required: true, defaultValue: 'Ready', options: statusOptions(['Ready', 'Cleaning', 'Maintenance', 'Out of Service']) },
]

const guestFields = [
  { name: 'first_name', label: 'First name', required: true, maxLength: 50 },
  { name: 'last_name', label: 'Last name', required: true, maxLength: 50 },
  { name: 'national_id', label: 'National ID', required: true, maxLength: 20, help: 'This value is submitted only to the backend and is never returned by its guest routes.' },
  { name: 'phone', label: 'Phone', required: true, maxLength: 20 },
  { name: 'email', label: 'Email', type: 'email', maxLength: 100 },
  { name: 'nationality', label: 'Nationality', maxLength: 50 },
  { name: 'date_of_birth', label: 'Date of birth', type: 'date' },
  { name: 'address', label: 'Address', type: 'textarea', wide: true, maxLength: 2000 },
]

const reservationFields = [
  { name: 'guest_id', label: 'Guest ID', type: 'number', min: 1, required: true, help: 'Use an existing guest ID from the Guests page.' },
  { name: 'num_guests', label: 'Number of guests', type: 'number', min: 1, required: true },
  { name: 'check_in_date', label: 'Check-in date', type: 'date', required: true },
  { name: 'check_out_date', label: 'Check-out date', type: 'date', required: true, validate: validateCheckoutDate },
  { name: 'notes', label: 'Reservation notes', type: 'textarea', wide: true, maxLength: 2000 },
]

const reservationEditFields = [
  ...reservationFields,
  { name: 'status', label: 'Status', type: 'select', required: true, options: statusOptions(['Pending', 'Confirmed', 'Checked-in', 'Checked-out', 'Cancelled']) },
]

const paymentFields = [
  { name: 'invoice_id', label: 'Invoice ID', type: 'number', min: 1, required: true, help: 'The API does not expose an invoice lookup.' },
  { name: 'amount', label: 'Amount', type: 'text', inputMode: 'decimal', required: true, validate: validatePaymentAmount, help: 'Use a positive decimal amount with up to two fractional digits.' },
  { name: 'payment_method', label: 'Payment method', type: 'select', required: true, options: statusOptions(['Cash', 'Credit Card', 'Debit Card', 'Bank Transfer']) },
  { name: 'transaction_reference', label: 'Transaction reference', maxLength: 50 },
]

const resourceDefinitions = {
  hotels: {
    title: 'Hotels',
    eyebrow: 'PROPERTY',
    description: 'View your assigned property and its operating status.',
    idField: 'hotel_id',
    columns: [
      { key: 'hotel_name', label: 'Property' },
      { key: 'hotel_code', label: 'Code' },
      { key: 'city', label: 'City' },
      { key: 'country', label: 'Country' },
      { key: 'email', label: 'Email' },
      { key: 'is_active', label: 'Status', render: (value) => <StatusBadge value={value ? 'Active' : 'Inactive'} /> },
    ],
    editFields: hotelFields,
    toPayload: (values) => values,
    confirmDelete: (row) => `Deactivate ${row.hotel_name}?`,
    deleteLabel: 'Deactivate',
    deleteAllowed: (row) => row.is_active,
  },
  rooms: {
    title: 'Rooms',
    eyebrow: 'ROOM OPERATIONS',
    description: 'Keep an eye on room readiness and update room details.',
    idField: 'room_id',
    columns: [
      { key: 'room_number', label: 'Room' },
      { key: 'floor', label: 'Floor' },
      { key: 'room_type_id', label: 'Room type ID' },
      { key: 'operational_status', label: 'Status', render: (value) => <StatusBadge value={value} /> },
    ],
    createFields: roomFields,
    editFields: roomFields,
    toPayload: (values) => values,
    confirmDelete: (row) => `Mark room ${row.room_number} as Out of Service?`,
    deleteLabel: 'Mark out of service',
    deleteAllowed: (row) => row.operational_status !== 'Out of Service',
  },
  guests: {
    title: 'Guests',
    eyebrow: 'GUEST RELATIONS',
    description: 'Manage guest records while keeping private identity details protected.',
    idField: 'guest_id',
    columns: [
      { key: 'guest_id', label: 'Guest ID' },
      { key: 'first_name', label: 'First name' },
      { key: 'last_name', label: 'Last name' },
      { key: 'email', label: 'Email' },
      { key: 'phone', label: 'Phone' },
    ],
    createFields: guestFields,
    toPayload: (values) => values,
    confirmDelete: (row) => `Delete guest ${row.first_name} ${row.last_name}?`,
    deleteLabel: 'Delete',
    contractNotice: 'Guest responses intentionally omit national ID, date of birth, and address. The API requires a full guest representation for updates, so guest editing is disabled to avoid overwriting those unavailable values.',
  },
  reservations: {
    title: 'Reservations',
    eyebrow: 'STAYS & BOOKINGS',
    description: 'Review stay dates, guest counts, and reservation status.',
    idField: 'reservation_id',
    columns: [
      { key: 'reservation_id', label: 'Reservation' },
      { key: 'guest_id', label: 'Guest ID' },
      { key: 'check_in_date', label: 'Check-in' },
      { key: 'check_out_date', label: 'Check-out' },
      { key: 'num_guests', label: 'Guests' },
      { key: 'status', label: 'Status', render: (value) => <StatusBadge value={value} /> },
    ],
    createFields: [
      ...reservationFields,
      { name: 'room_id', label: 'Room ID', type: 'number', min: 1, required: true, help: 'Room assignment is required. Only Ready rooms can be booked.' },
      { name: 'guests_in_room', label: 'Guests in room', type: 'number', min: 1, required: true, validate: validateAssignedGuests },
    ],
    editFields: reservationEditFields,
    toPayload: (values, editing) => {
      const { room_id, guests_in_room, ...reservation } = values
      if (editing) return reservation
      return {
        ...reservation,
        rooms: [{ room_id, guests_in_room }],
      }
    },
    confirmDelete: (row) => `Cancel reservation ${row.reservation_id}?`,
    deleteLabel: 'Cancel',
    deleteAllowed: (row) => ['Pending', 'Confirmed'].includes(row.status),
    includeGuestId: true,
  },
  payments: {
    title: 'Payments',
    eyebrow: 'PAYMENT RECORDS',
    description: 'Review recorded payments and manage payment status.',
    idField: 'payment_id',
    columns: [
      { key: 'payment_id', label: 'Payment' },
      { key: 'invoice_id', label: 'Invoice' },
      { key: 'amount', label: 'Amount' },
      { key: 'payment_method', label: 'Method' },
      { key: 'status', label: 'Status', render: (value) => <StatusBadge value={value} /> },
    ],
    createFields: paymentFields,
    editFieldsForRole: (role) => role === 'Accountant'
      ? [{ name: 'status', label: 'Status', type: 'select', required: true, options: statusOptions(['Completed', 'Pending', 'Failed', 'Refunded']) }]
      : null,
    toPayload: (values, editing, role) => {
      if (editing && role === 'Accountant') return { status: values.status }
      const { invoice_id, ...payment } = values
      return payment
    },
    confirmDelete: (row) => `Refund payment ${row.payment_id}?`,
    deleteLabel: 'Refund',
    deleteAllowed: (row) => row.status !== 'Refunded',
    contractNotice: 'Payment responses omit transaction references. Status-only updates are available to Accountants; broader payment edits are disabled because the API response does not provide enough data to safely resubmit a full update.',
  },
}

function StatusBadge({ value }) {
  const normalized = String(value ?? '').toLowerCase().replace(/[^a-z]+/g, '-')
  return <span className={`status-pill status-${normalized}`}>{value ?? '—'}</span>
}

function toInitialValues(row, fields) {
  return Object.fromEntries(fields.map((field) => [field.name, row[field.name] ?? '']))
}

function ResourcePage({ resource }) {
  const definition = resourceDefinitions[resource]
  const { user } = useAuth()
  const [rows, setRows] = useState([])
  const [loading, setLoading] = useState(true)
  const [requestError, setRequestError] = useState('')
  const [success, setSuccess] = useState('')
  const [query, setQuery] = useState('')
  const [page, setPage] = useState(1)
  const [modal, setModal] = useState(null)
  const [modalError, setModalError] = useState('')
  const [saving, setSaving] = useState(false)

  const loadRows = useCallback(async () => {
    setLoading(true)
    setRequestError('')
    try {
      const response = await api.get(`/${resource}`)
      if (!Array.isArray(response.data)) {
        throw new Error(`The API returned an unexpected ${definition.title.toLowerCase()} collection.`)
      }
      setRows(response.data)
      setPage(1)
    } catch (error) {
      setRequestError(getApiError(error))
    } finally {
      setLoading(false)
    }
  }, [definition.title, resource])

  useEffect(() => {
    loadRows()
  }, [loadRows])

  const updateAllowed = can(user?.role, resource, 'update')
  const deleteAllowed = can(user?.role, resource, 'delete')
  const createAllowed = can(user?.role, resource, 'create') && Boolean(definition.createFields)
  const editFields = definition.editFieldsForRole
    ? definition.editFieldsForRole(user?.role)
    : definition.editFields
  const columns = definition.columns.filter(
    (column) => !(resource === 'reservations' && user?.role === 'Service Staff' && column.key === 'guest_id'),
  )

  const filteredRows = useMemo(() => {
    const needle = query.trim().toLowerCase()
    if (!needle) return rows
    return rows.filter((row) => Object.values(row).some((value) => String(value ?? '').toLowerCase().includes(needle)))
  }, [query, rows])
  const pageCount = Math.max(1, Math.ceil(filteredRows.length / 10))
  const visibleRows = filteredRows.slice((page - 1) * 10, page * 10)

  function openCreate() {
    setModalError('')
    setModal({ mode: 'create' })
  }

  function openEdit(row) {
    if (!editFields || !updateAllowed) return
    setModalError('')
    setModal({ mode: 'edit', row })
  }

  async function save(values) {
    setSaving(true)
    setModalError('')
    const editing = modal.mode === 'edit'
    const rowId = modal.row?.[definition.idField]
    try {
      const payload = definition.toPayload(values, editing, user?.role)
      if (editing) {
        await api.put(`/${resource}/${rowId}`, payload)
      } else {
        await api.post(`/${resource}`, payload)
      }
      setModal(null)
      setSuccess(editing ? `${definition.title.slice(0, -1)} updated.` : `${definition.title.slice(0, -1)} created.`)
      await loadRows()
    } catch (error) {
      setModalError(getApiError(error))
    } finally {
      setSaving(false)
    }
  }

  async function remove(row) {
    const id = row[definition.idField]
    if (!window.confirm(definition.confirmDelete(row))) return
    setRequestError('')
    setSuccess('')
    try {
      await api.delete(`/${resource}/${id}`)
      setSuccess(`${definition.deleteLabel} request completed.`)
      await loadRows()
    } catch (error) {
      setRequestError(getApiError(error))
    }
  }

  function renderActions(row) {
    const canEdit = updateAllowed && editFields
    const canDelete = deleteAllowed && definition.deleteAllowed(row)
    if (!canEdit && !canDelete) return <span className="text-secondary">—</span>
    return (
      <div className="d-flex justify-content-end gap-2">
        {canEdit && (
          <button type="button" className="btn btn-sm btn-light action-button" onClick={() => openEdit(row)}>
            Edit
          </button>
        )}
        {canDelete && (
          <button type="button" className="btn btn-sm btn-light action-button action-button-danger" onClick={() => remove(row)}>
            {definition.deleteLabel}
          </button>
        )}
      </div>
    )
  }

  if (!can(user?.role, resource, 'read')) {
    return (
      <div className="access-denied surface-card">
        <div className="eyebrow">ACCESS RESTRICTED</div>
        <h1>{definition.title}</h1>
        <p>Your current employee role does not have permission to view this resource.</p>
      </div>
    )
  }

  const formFields = modal?.mode === 'edit' ? editFields : definition.createFields
  const title = modal?.mode === 'edit' ? `Edit ${definition.title.slice(0, -1).toLowerCase()}` : `Add ${definition.title.slice(0, -1).toLowerCase()}`

  return (
    <>
      <PageHeader
        eyebrow={definition.eyebrow}
        title={definition.title}
        description={definition.description}
        action={createAllowed && (
          <button type="button" className="btn btn-primary" onClick={openCreate}>
            <span className="button-plus" aria-hidden="true">+</span> Add {definition.title.slice(0, -1)}
          </button>
        )}
      />
      {definition.contractNotice && (
        <AlertMessage type="info" className="contract-notice">{definition.contractNotice}</AlertMessage>
      )}
      {requestError && <AlertMessage type="danger" onClose={() => setRequestError('')}>{requestError}</AlertMessage>}
      {success && <AlertMessage type="success" onClose={() => setSuccess('')}>{success}</AlertMessage>}

      <section className="surface-card resource-card">
        <div className="resource-toolbar">
          <div>
            <div className="eyebrow">YOUR HOTEL</div>
            <h2>{definition.title} directory</h2>
          </div>
          <div className="resource-toolbar-controls">
            <div className="search-field">
              <span aria-hidden="true">⌕</span>
              <input
                className="form-control"
                type="search"
                value={query}
                onChange={(event) => {
                  setQuery(event.target.value)
                  setPage(1)
                }}
                placeholder={`Search ${definition.title.toLowerCase()}`}
                aria-label={`Search ${definition.title.toLowerCase()}`}
              />
            </div>
            <button type="button" className="btn btn-outline-secondary" onClick={loadRows} disabled={loading}>
              Refresh
            </button>
          </div>
        </div>

        {loading ? (
          <LoadingState label={`Loading ${definition.title.toLowerCase()}…`} />
        ) : (
          <>
            <DataTable
              columns={columns}
              rows={visibleRows}
              rowKey={definition.idField}
              emptyMessage={query ? 'No matching records' : `No ${definition.title.toLowerCase()} found`}
              renderActions={(createAllowed || updateAllowed || deleteAllowed) ? renderActions : null}
            />
            <Pagination
              page={page}
              pageCount={pageCount}
              itemCount={filteredRows.length}
              onChange={setPage}
            />
          </>
        )}
      </section>

      {modal && formFields && (
        <FormModal
          title={title}
          fields={formFields}
          initialValues={modal.mode === 'edit' ? toInitialValues(modal.row, formFields) : {}}
          submitLabel={modal.mode === 'edit' ? 'Save changes' : 'Create record'}
          busy={saving}
          error={modalError}
          onSubmit={save}
          onClose={() => {
            if (!saving) {
              setModal(null)
              setModalError('')
            }
          }}
        />
      )}
    </>
  )
}

export function HotelsPage() { return <ResourcePage resource="hotels" /> }
export function RoomsPage() { return <ResourcePage resource="rooms" /> }
export function GuestsPage() { return <ResourcePage resource="guests" /> }
export function ReservationsPage() { return <ResourcePage resource="reservations" /> }
export function PaymentsPage() { return <ResourcePage resource="payments" /> }
