# Hotel Management Frontend

The frontend is a React and Vite application using JavaScript JSX, Bootstrap,
React Router, and Axios.

## Run locally

From this directory, copy `.env.example` to `.env`, then run:

```powershell
npm install
npm run dev
```

Vite serves the app at `http://127.0.0.1:5173` and proxies `/api` requests to
`VITE_API_PROXY_TARGET` (default `http://127.0.0.1:8080`). Set
`VITE_API_BASE_URL` to the API's base URL including `/api`; for a direct
cross-origin API URL, the API host must allow the frontend origin with CORS.

Create a production bundle with `npm run build`.
Production builds require `VITE_API_BASE_URL` to be set to the deployed API
origin including `/api`; the Vite development proxy is not used in the bundle.
Render also rewrites unknown static-site paths to `/index.html` so React Router
can serve direct navigation to nested pages.

## Backend requirements

The frontend does not apply migrations, provision employees, or create
credentials. The API requires its PostgreSQL connection environment and
migration 0009 plus an explicitly provisioned employee before login can work.
See `../backend/API.md` and `../backend/README.md` for the backend setup.

The current API does not expose room-type or invoice lookup routes, an employee
profile route, or guest identity fields in guest responses. The UI therefore
accepts room-type and invoice IDs, shows session data on Profile, and disables
guest edits that would require resubmitting private values the API omits.
