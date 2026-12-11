# C++ PostgreSQL Backend

This C++20 backend uses Drogon for REST, libpqxx for PostgreSQL, Argon2id for
password hashes, and signed JWT bearer tokens. It retains the existing
transaction-scoped repositories, connection check, and rollback-only CRUD
smoke executable. See [`API.md`](API.md) for routes, request shapes, and access
rules.

## Requirements

- PostgreSQL Server and an initialized hotel database.
- Visual Studio 2022 or newer with **Desktop development with C++** and
  a Windows SDK.
- CMake 3.21 or later.
- Git.
- vcpkg, used to install libpqxx, Drogon, jwt-cpp, and Argon2.

## Configure the database

Apply the SQL baseline/migration as described in [`database/README.md`](../database/README.md).
The connection layer requires `PGDATABASE` and `PGUSER`; `PGHOST` and `PGPORT`
are optional libpq settings. Provide authentication using `PGPASSWORD`, a
PostgreSQL password file, or the database's configured authentication method.
Credentials are never stored in project files.

## Install vcpkg

Run these commands once in PowerShell. If vcpkg is already cloned at this path,
skip the `git clone` command.

```powershell
New-Item -ItemType Directory -Force 'C:\dev' | Out-Null
$env:VCPKG_ROOT = 'C:\dev\vcpkg'
git clone https://github.com/microsoft/vcpkg.git $env:VCPKG_ROOT
& "$env:VCPKG_ROOT\bootstrap-vcpkg.bat"
```

## Configure and build

From the project root:

```powershell
Set-Location 'D:\projects\hotel-management-system'
$env:VCPKG_ROOT = 'C:\dev\vcpkg'
cmake -S .\backend -B .\backend\build `
  -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake" `
  -DVCPKG_MANIFEST_MODE=ON
cmake --build .\backend\build --config Release
```

The vcpkg manifest installs the backend dependencies during CMake configuration. The first
configuration can take several minutes while dependencies are downloaded and
built.

## Run the connection check

Set the connection settings in the same PowerShell session. The password prompt
does not echo the password, and the password is only placed in the current
process environment while the executable runs. Set `PGDATABASE` to the
database name that was explicitly confirmed for this installation.

```powershell
$env:PGHOST = 'localhost'
$env:PGPORT = '5432'
$env:PGDATABASE = 'hotel_management'
$env:PGUSER = Read-Host 'Existing PostgreSQL role'
$securePassword = Read-Host 'PostgreSQL password' -AsSecureString
$env:PGPASSWORD = [System.Net.NetworkCredential]::new('', $securePassword).Password

try {
    & .\backend\build\Release\hotel_db_connection.exe
    if ($LASTEXITCODE -ne 0) {
        throw 'The PostgreSQL connection check failed.'
    }
}
finally {
    Remove-Item Env:PGPASSWORD -ErrorAction SilentlyContinue
    $securePassword.Dispose()
}
```

Expected output includes the active database name, role, and server version.
The program reports a clear error and returns a non-zero exit code if the
connection or query fails.

## Run the CRUD smoke test

After loading the schema and development seed data, run:

```powershell
& .\backend\build\Release\hotel_db_crud_smoke.exe
```

The smoke test checks CRUD for each repository using parameterized SQL inside
one transaction and rolls the entire transaction back. It requires at least
one employee and room type to support reservation/payment foreign keys.
Repository methods accept a caller-owned transaction so related operations can
be committed or rolled back together; database constraint errors propagate to
the caller.

## Start the REST API

The API requires migration 0009 to be applied and at least one employee to be
provisioned. Migration 0009 is intentionally not applied by CMake or the server.
Follow `database/README.md` for an explicit database backup and migration
procedure. Set `PGDATABASE`, `PGUSER`, and any required `PGHOST`, `PGPORT`, and
`PGPASSWORD` values in the same PowerShell session.

For an interactive local session, configure PostgreSQL access without putting
the password in project files or command history:

```powershell
$env:PGHOST = 'localhost'
$env:PGPORT = '5432'
$env:PGDATABASE = 'hotel_management'
$env:PGUSER = Read-Host 'Existing PostgreSQL role'
$pgSecurePassword = Read-Host 'PostgreSQL password' -AsSecureString
$env:PGPASSWORD = [System.Net.NetworkCredential]::new('', $pgSecurePassword).Password
```

Generate a fresh signing secret for the current local run, set the API
configuration, and launch the Release server:

```powershell
$secretBytes = New-Object byte[] 48
$rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
$rng.GetBytes($secretBytes)
$env:HOTEL_JWT_SECRET = [Convert]::ToBase64String($secretBytes)
$rng.Dispose()

$env:HOTEL_API_ADDRESS = '127.0.0.1'
$env:HOTEL_API_PORT = '8080'
$env:HOTEL_CORS_ORIGIN = 'http://127.0.0.1:5173'
$env:HOTEL_JWT_LIFETIME_MINUTES = '30'
$env:HOTEL_API_DATABASE_WORKERS = '4'
& .\backend\build\Release\hotel_api_server.exe
```

Keep the secret private and consistent across API instances; changing it
invalidates existing tokens. The default bind address is loopback. Change it
only when remote access is required and protected by a trusted network/TLS
terminator.

### Provision an employee

After migration 0009, an authorized database operator can assign an existing
active employee to an active hotel and role. This command prompts twice for a
hidden password, hashes it with Argon2id, and commits only when the employee,
hotel, and role all exist. It does not create an employee or a default account.

```powershell
& .\backend\build\Release\hotel_admin_provision.exe 12 1 Manager
```

The first argument is an existing `employee_id`; the second is an existing
`hotel_id`; the final argument must be `Admin`, `Manager`, `Receptionist`,
`Accountant`, or `Service Staff`.

### Test the API

After signing in as an assigned Admin or Manager through `POST /api/auth/login`,
set the returned token and run the read-only smoke script. It checks an
authenticated success, invalid ID handling, and missing authentication without
modifying database records:

```powershell
$email = Read-Host 'Provisioned employee email'
$secureLoginPassword = Read-Host 'Employee password' -AsSecureString
$loginPassword = [System.Net.NetworkCredential]::new('', $secureLoginPassword).Password
$loginBody = @{ email = $email; password = $loginPassword } | ConvertTo-Json
$login = Invoke-RestMethod -Method Post -Uri 'http://127.0.0.1:8080/api/auth/login' `
  -ContentType 'application/json' -Body $loginBody
$env:HOTEL_TEST_TOKEN = $login.access_token
& .\backend\tests\api_smoke.ps1
```

The compiled `hotel_api_unit_tests` target exercises role policies, JWT
validation, and password hashing without connecting to PostgreSQL. Run it from
the CMake Tools test panel after building the Release configuration.
