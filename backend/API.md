# Hotel Management REST API

The API is a C++20 Drogon server backed by the existing libpqxx repositories.
All protected resources are scoped to the hotel assigned to the authenticated
employee. The application does not apply database migrations or create employee
accounts at startup.

## Authentication and authorization

`POST /api/auth/login` accepts an employee email and password and returns a
short-lived JWT. Send it on protected requests as
`Authorization: Bearer <access_token>`. Tokens include the employee ID, role,
hotel ID, issue/expiry times, issuer, and a random token ID.

An employee needs an assigned `hotel_id` and an Argon2id `password_hash` to log
in. Existing employees are deliberately not assigned or given passwords by
migration 0009. An authorized operator provisions an employee using the CLI
documented in `README.md`.

Roles are restricted to their assigned hotel:

| Role | Access |
| --- | --- |
| Admin | Read/update/deactivate own hotel; full supported room, guest, reservation, and payment operations |
| Manager | Read own hotel; full supported room, guest, reservation, and payment operations |
| Receptionist | Read hotels, rooms, and payments; read/create/update guests and reservations |
| Accountant | Read hotel operations; read/create/update/refund payments |
| Service Staff | Read rooms and reservations; guest IDs and reservation notes are omitted |

`POST /api/hotels` is intentionally forbidden: hotel provisioning requires an
out-of-band administrative process. Cross-hotel resources return 404 to avoid
disclosing whether another tenant's record exists. Missing/invalid
authentication returns 401; insufficient role access returns 403.
An inactive hotel cannot use its operational endpoints; an assigned Admin may
reactivate it through `PUT /hotels/{id}`.

Guest response bodies omit national ID, date of birth, and address. Those fields
may be supplied when creating/updating a guest, but are never returned by these
routes. Service Staff reservation responses also omit guest IDs and notes.

## Endpoints

Every endpoint below is prefixed by `/api`. Collection GETs return JSON arrays;
item GETs return one JSON object. POST and PUT bodies must be JSON objects.
DELETE operations return 204 with no body. Payment DELETE records a refund
status; it does not physically delete payment history. Hotel DELETE deactivates
the hotel, room DELETE marks the room `Out of Service`, and reservation DELETE
cancels a pending/confirmed reservation. Guest DELETE deletes the guest (and
its membership rows) only when no other hotel's membership or reservation
references it; database constraints reject deletion otherwise.

| Resource | Collection | Item |
| --- | --- | --- |
| Hotels | `GET /hotels`, `POST /hotels` (403) | `GET /hotels/{id}`, `PUT /hotels/{id}`, `DELETE /hotels/{id}` |
| Rooms | `GET /rooms`, `POST /rooms` | `GET /rooms/{id}`, `PUT /rooms/{id}`, `DELETE /rooms/{id}` |
| Guests | `GET /guests`, `POST /guests` | `GET /guests/{id}`, `PUT /guests/{id}`, `DELETE /guests/{id}` |
| Reservations | `GET /reservations`, `POST /reservations` | `GET /reservations/{id}`, `PUT /reservations/{id}`, `DELETE /reservations/{id}` |
| Payments | `GET /payments`, `POST /payments` | `GET /payments/{id}`, `PUT /payments/{id}`, `DELETE /payments/{id}` |

`PUT` uses a full resource representation rather than a partial patch. The
hotel ID is derived from the JWT and must not be sent by clients.
For payment updates, Accountants may submit only `status`; other permitted
payment-updating roles submit the payment fields. Monetary `amount` values are
decimal strings with at most two fractional digits.

## Request examples

Login:

```json
{
  "email": "operator@example.com",
  "password": "replace-with-provisioned-secret"
}
```

Successful login response:

```json
{
  "access_token": "<signed-jwt>",
  "token_type": "Bearer",
  "expires_in": 1800,
  "user": {
    "employee_id": 12,
    "hotel_id": 1,
    "role": "manager"
  }
}
```

Create a room:

```json
{
  "room_number": "401",
  "floor": 4,
  "room_type_id": 2,
  "operational_status": "Ready"
}
```

Create a guest:

```json
{
  "first_name": "Amina",
  "last_name": "Example",
  "national_id": "DEMO-PASSPORT-01",
  "email": "amina@example.test",
  "phone": "+10000000000",
  "nationality": "Example",
  "date_of_birth": "1990-01-15",
  "address": "Example address"
}
```

Create a reservation (room assignment is required):

```json
{
  "guest_id": 15,
  "check_in_date": "2027-06-10",
  "check_out_date": "2027-06-12",
  "num_guests": 2,
  "notes": "Late arrival",
  "rooms": [
    {
      "room_id": 8,
      "guests_in_room": 2
    }
  ]
}
```

Create a payment:

```json
{
  "invoice_id": 20,
  "amount": "250.00",
  "payment_method": "Credit Card",
  "transaction_reference": "DEMO-REF-0001"
}
```

Example `201 Created` room response:

```json
{
  "room_id": 31,
  "hotel_id": 1,
  "room_number": "401",
  "floor": 4,
  "room_type_id": 2,
  "operational_status": "Ready"
}
```

Example hotel response:

```json
{
  "hotel_id": 1,
  "hotel_code": "LEGACY",
  "hotel_name": "Legacy Hotel",
  "address": "Example address",
  "city": "Example City",
  "country": "Example Country",
  "phone": null,
  "email": null,
  "is_active": true
}
```

Successful DELETE requests return `204 No Content` with an empty body.

Errors use a consistent JSON envelope:

```json
{
  "error": {
    "code": "invalid_id",
    "message": "Resource ID must be a positive integer."
  }
}
```

Validation errors return 400, unauthenticated requests 401, forbidden actions
403, missing or cross-tenant resources 404, database constraint conflicts 409,
overloaded worker queue 503, and unexpected server/database failures 500.

## Running and testing

See `README.md` for environment setup, the server command, employee provisioning,
and the PowerShell API smoke test. Migration 0009 must be reviewed and applied
separately before authentication can work; it is not applied by the server.
