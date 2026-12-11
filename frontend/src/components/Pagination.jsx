export default function Pagination({ page, pageCount, onChange, itemCount }) {
  if (pageCount <= 1) return null
  const first = (page - 1) * 10 + 1
  const last = Math.min(page * 10, itemCount)

  return (
    <div className="pagination-bar">
      <span>Showing {first}–{last} of {itemCount}</span>
      <div className="btn-group btn-group-sm" role="group" aria-label="Pagination">
        <button className="btn btn-outline-secondary" disabled={page === 1} onClick={() => onChange(page - 1)}>
          Previous
        </button>
        <button className="btn btn-outline-secondary" disabled={page === pageCount} onClick={() => onChange(page + 1)}>
          Next
        </button>
      </div>
    </div>
  )
}
