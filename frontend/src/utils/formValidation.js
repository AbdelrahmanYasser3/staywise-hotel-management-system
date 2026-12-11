const hotelCodePattern = /^[A-Z0-9][A-Z0-9_-]{1,19}$/
const paymentAmountPattern = /^\d{1,8}(\.\d{1,2})?$/

export function validateHotelCode(value) {
  return hotelCodePattern.test(value)
    ? ''
    : 'Hotel code must be 2–20 characters, start with an uppercase letter or number, and contain only uppercase letters, numbers, underscores, or hyphens.'
}

export function validatePaymentAmount(value) {
  const amount = String(value ?? '')
  return paymentAmountPattern.test(amount) && Number(amount) > 0
    ? ''
    : 'Amount must be greater than zero and use no more than 8 digits and 2 decimal places.'
}

export function validateCheckoutDate(value, values) {
  return value > values.check_in_date
    ? ''
    : 'Check-out date must be after check-in.'
}

export function validateAssignedGuests(value, values) {
  return Number.isInteger(Number(value))
    && Number(value) > 0
    && Number(value) === Number(values.num_guests)
    ? ''
    : 'Guests assigned to the room must equal the reservation guest total.'
}

export function validateFields(fields, values) {
  for (const field of fields) {
    const value = values[field.name]
    if (field.required && (value === '' || value === null || value === undefined)) {
      return `${field.label} is required.`
    }
    if (value !== '' && value !== null && value !== undefined && field.validate) {
      const error = field.validate(value, values)
      if (error) return error
    }
  }
  return ''
}

export function submitIfValid(fields, values, onSubmit) {
  const error = validateFields(fields, values)
  if (error) return { submitted: false, error }
  onSubmit(values)
  return { submitted: true, error: '' }
}
