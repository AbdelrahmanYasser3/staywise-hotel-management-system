# Staywise demonstration deployment

This project is prepared for a Render Docker web service, a Render static site,
and a Neon PostgreSQL database. Nothing in the application starts a migration
or imports data automatically.

## Render services

The root `render.yaml` defines both services and the static-site SPA rewrite.
Create the services from that blueprint, or use these settings in the Render
dashboard:

- **API:** Docker web service, Dockerfile `backend/Dockerfile`, build context
  the project root, health check `/health`.
- **Frontend:** static site rooted at `frontend`, build command
  `npm ci && npm run build`, publish directory `dist`, and rewrite `/*` to
  `/index.html`.

Set the API's `HOTEL_CORS_ORIGIN` to the exact deployed frontend origin, such as
`https://staywise-frontend.onrender.com` (no path or trailing slash). Set
`HOTEL_JWT_SECRET` to a newly generated, private value of at least 32 bytes in
Render's environment settings. Do not put either value in source control.
Render supplies `PORT`; the server binds to `0.0.0.0` and uses that port.

Set the frontend build variable `VITE_API_BASE_URL` to the API origin plus
`/api`, for example `https://staywise-api.onrender.com/api`. This value is
public and is embedded in the frontend bundle; it must not contain credentials.
Production builds fail if it is missing. The Vite proxy is for local
development only.

Set the API's PostgreSQL settings using Neon connection details:
`PGHOST`, `PGPORT`, `PGDATABASE`, `PGUSER`, `PGPASSWORD`, and `PGSSLMODE=require`.
Keep credentials in Render's environment settings, not in source files or
build arguments. The application uses libpq's standard `PG*` settings and
never prints the password or connection string. Use the pooled Neon host if
the selected plan/integration recommends it.

## Prepare and import demo data into Neon

Do not use the local database or the existing file under `backups/` for this
process. Do not copy a database dump into the repository. Use either a fresh
Neon database built from the SQL scripts with synthetic data, or a separately
prepared database whose personal data has been sanitized and reviewed before
export. Never publish screenshots or demo responses containing real guest
personal information.

For a fresh Neon database:

1. Create a Neon project/database and a least-privilege application role.
   Keep the owner/admin role separate from the API role where practical.
2. With the new, empty Neon database selected in the import terminal, run
   `setup.sql` to create the baseline schema and migration 0008. Then apply
   migration 0009 explicitly:

   ```sh
   psql -v ON_ERROR_STOP=1 -f setup.sql
   psql -1 -v ON_ERROR_STOP=1 \
     -f database/migrations/0009_employee_auth_and_guest_tenants.sql
   ```

   Set `PGHOST`, `PGPORT`, `PGDATABASE`, `PGUSER`, `PGPASSWORD`, and
   `PGSSLMODE=require` in the import terminal from Neon. Do not put a password
   in a command argument or committed file.
3. Use only synthetic demo records. `06_sample_data.sql` contains fictional
   example records; inspect and adapt it before importing. If applying it after
   migration 0009, also explicitly assign a demo employee to an active hotel
   and role, and create hotel/guest memberships as needed. Do not use any
   unreviewed local export.
4. Provision the demo employee's password with `hotel_admin_provision` after
   building the backend. The employee must already have an assigned active
   `hotel_id` and role. Use a unique demo-only password and share it only via
   the intended demonstration channel.
5. Before enabling the public frontend, verify migration `0009` is recorded in
   `schema_migrations`, confirm all records are synthetic, and check API
   responses for any identifying guest data.

For a reviewed, sanitized custom-format dump from a separate staging database,
configure the Neon `PG*` environment in the import terminal and run
`pg_restore --no-owner --no-privileges --exit-on-error --dbname "$PGDATABASE" path/to/sanitized-demo.dump`.
Confirm that the restored schema includes migrations 0008 and 0009 before
starting the API. Do not restore an unreviewed production or personal-data
dump.

## Local verification

Set `VITE_API_BASE_URL` to a non-secret API URL ending in `/api` for a
production bundle. For local development, the Vite proxy remains available
and targets `http://127.0.0.1:8080` by default.
