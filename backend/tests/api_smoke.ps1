param(
    [string]$BaseUrl = "http://127.0.0.1:8080"
)

$ErrorActionPreference = 'Stop'

if ([string]::IsNullOrWhiteSpace($env:HOTEL_TEST_TOKEN)) {
    throw 'Set HOTEL_TEST_TOKEN to a token from a provisioned test employee.'
}

$headers = @{ Authorization = "Bearer $env:HOTEL_TEST_TOKEN" }
$hotels = Invoke-RestMethod -Method Get -Uri "$BaseUrl/api/hotels" -Headers $headers
if ($null -eq $hotels) {
    throw 'Expected GET /api/hotels to return JSON.'
}

try {
    Invoke-RestMethod -Method Get -Uri "$BaseUrl/api/rooms/not-an-id" -Headers $headers
    throw 'Expected an invalid resource ID to be rejected.'
}
catch {
    $status = [int]$_.Exception.Response.StatusCode
    if ($status -ne 400) {
        throw "Expected HTTP 400 for an invalid resource ID; received HTTP $status."
    }
}

try {
    Invoke-RestMethod -Method Get -Uri "$BaseUrl/api/hotels"
    throw 'Expected an unauthenticated request to be rejected.'
}
catch {
    $status = [int]$_.Exception.Response.StatusCode
    if ($status -ne 401) {
        throw "Expected HTTP 401 without a token; received HTTP $status."
    }
}

Write-Host 'API smoke tests passed.'
