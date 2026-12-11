const allOperations = ['read', 'create', 'update', 'delete']

const apiRoleNames = new Map([
  ['admin', 'Admin'],
  ['manager', 'Manager'],
  ['receptionist', 'Receptionist'],
  ['accountant', 'Accountant'],
  ['service_staff', 'Service Staff'],
])

const rolePermissions = {
  Admin: {
    hotels: ['read', 'update', 'delete'],
    rooms: allOperations,
    guests: allOperations,
    reservations: allOperations,
    payments: allOperations,
  },
  Manager: {
    hotels: ['read'],
    rooms: allOperations,
    guests: allOperations,
    reservations: allOperations,
    payments: allOperations,
  },
  Receptionist: {
    hotels: ['read'],
    rooms: ['read'],
    guests: ['read', 'create', 'update'],
    reservations: ['read', 'create', 'update'],
    payments: ['read'],
  },
  Accountant: {
    hotels: ['read'],
    rooms: ['read'],
    guests: ['read'],
    reservations: ['read'],
    payments: allOperations,
  },
  'Service Staff': {
    rooms: ['read'],
    reservations: ['read'],
  },
}

export function normalizeRole(role) {
  return typeof role === 'string' ? apiRoleNames.get(role) ?? null : null
}

export function can(role, resource, action) {
  if (typeof role !== 'string' || !Object.prototype.hasOwnProperty.call(rolePermissions, role)) {
    return false
  }
  return rolePermissions[role][resource]?.includes(action) ?? false
}

export function canRead(role, resource) {
  return can(role, resource, 'read')
}
