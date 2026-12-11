export default function DataTable({ columns, rows, rowKey, emptyMessage, renderActions }) {
  return (
    <div className="table-responsive">
      <table className="table align-middle data-table">
        <thead>
          <tr>
            {columns.map((column) => <th key={column.key}>{column.label}</th>)}
            {renderActions && <th className="text-end">Actions</th>}
          </tr>
        </thead>
        <tbody>
          {rows.length ? rows.map((row, index) => (
            <tr key={row[rowKey] ?? index}>
              {columns.map((column) => (
                <td key={column.key}>
                  {column.render ? column.render(row[column.key], row) : (row[column.key] ?? '—')}
                </td>
              ))}
              {renderActions && <td className="text-end">{renderActions(row)}</td>}
            </tr>
          )) : (
            <tr>
              <td colSpan={columns.length + (renderActions ? 1 : 0)}>
                <div className="table-empty">
                  <span className="empty-mark">—</span>
                  <strong>{emptyMessage || 'No records to show yet'}</strong>
                  <span>Records will appear here when the API returns data.</span>
                </div>
              </td>
            </tr>
          )}
        </tbody>
      </table>
    </div>
  )
}
