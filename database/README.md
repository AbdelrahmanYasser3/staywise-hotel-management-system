# Database scripts

The original numbered SQL files are the baseline schema and development scripts.
`setup.sql` is for a new, empty database only; it creates the baseline objects
and applies migration `0008`. Do not rerun it against an initialized database.

## Existing databases

Before applying scripts, confirm the intended database name and inspect its
schema. The original bootstrap script uses `hotel_db`, while the C++ application
uses the `PGDATABASE` environment variable. Do not rely on an implicit default
database.

For a database that already has the baseline tables, views, and functions,
apply the migration once in a single transaction:

```powershell
$dbName = Read-Host 'Confirmed database name'
$dbUser = Read-Host 'Existing database owner role'
psql -1 -v ON_ERROR_STOP=1 -U $dbUser -d $dbName `
  -f .\database\migrations\0008_multi_hotel_guests.sql
```

Migration `0008` adds a hotels table, migrates existing customers to the
normalized `guests` table without copying or deleting guest records, assigns
existing rooms and reservations to a `LEGACY` hotel, and adds composite foreign
keys that prevent a reservation from being assigned rooms at another hotel.
The old `customers` name remains available as an automatically updatable view
for compatible legacy SQL. The scripts use `guests` directly so `ON CONFLICT`
continues to work.

To avoid changing existing room-number rules, the migration retains the
baseline global uniqueness constraint on `rooms.room_number`; this means room
numbers must remain unique across hotels until a separately approved constraint
migration relaxes that legacy rule.

## Development data and verification

Run `06_sample_data.sql` after setup/migration. It uses fictional data and
conflict-safe inserts. `05_test_schema.sql` runs its test writes inside a
transaction and rolls them back.

The C++ CRUD smoke executable also wraps its complete create/read/update/delete
cycle in one transaction and explicitly rolls it back. It requires the schema,
at least one employee, and one room type; it does not commit test data.

## REST API authentication migration (0009)

Migration 0009 is an additive, forward-only change required by the REST API.
It adds nullable employee password and hotel assignment fields, inserts the
Admin role only if absent, creates hotel-to-guest membership, and backfills
membership from existing reservations. It does not assign existing employees
or invent credentials. The migration is not applied automatically and must
remain unapplied until explicitly approved.

Take a custom-format backup first. The command uses the current `PG*`
environment variables and writes a timestamped backup without dropping or
recreating anything:

```powershell
New-Item -ItemType Directory -Force .\backups | Out-Null
$backup = ".\backups\hotel_management_$(Get-Date -Format 'yyyyMMdd-HHmmss').dump"
pg_dump --format=custom --file $backup --dbname hotel_management
if ($LASTEXITCODE -ne 0) { throw 'Database backup failed.' }
```

Only after confirming the backup and getting approval, apply migration 0009 in
a single transaction. Confirm the database name and use the existing
`PGUSER`/authentication environment:

```powershell
$dbName = Read-Host 'Confirm database name'
psql -1 -v ON_ERROR_STOP=1 -d $dbName `
  -f .\database\migrations\0009_employee_auth_and_guest_tenants.sql
```

There is deliberately no automatic down migration. Rolling back after employee
provisioning would discard password hashes and hotel assignments; removing
`hotel_guests` would also discard tenant membership associations. Any rollback
must be planned and approved as a separate database change after inspecting
whether those fields and associations are in use. The application and build
never apply or reverse this migration.
