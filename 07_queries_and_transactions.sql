-- =====================================================================
-- Hotel Management System
-- File: 07_queries_and_transactions.sql
-- Purpose: Demonstrate SELECT, JOIN, aggregates, subqueries, UPDATE,
--          DELETE, and transaction behavior using the demo dataset.
-- Run as: hotel_admin, connected to hotel_db
--   psql -U hotel_admin -d hotel_db -f 07_queries_and_transactions.sql
-- =====================================================================

\set ON_ERROR_STOP on
\pset pager off

\echo '1. Guests'
SELECT guest_id, first_name, last_name, email, phone, nationality
FROM guests
ORDER BY last_name, first_name;

\echo '2. Rooms with their type, rate, capacity, and operational status'
SELECT room_number, floor, type_name, base_rate, capacity, operational_status
FROM v_room_details
ORDER BY room_number;

\echo '3. Rooms available for a future date range'
SELECT room_id, room_number, floor, type_name, base_rate, capacity
FROM fn_available_rooms(CURRENT_DATE + 5, CURRENT_DATE + 7);

\echo '4. Reservations with customer and room details (JOIN)'
SELECT
    r.reservation_number,
    c.first_name || ' ' || c.last_name AS customer_name,
    r.check_in_date,
    r.check_out_date,
    r.status,
    rm.room_number,
    rr.guests_in_room,
    rr.nightly_rate_at_booking
FROM reservations r
JOIN guests c ON c.guest_id = r.guest_id
JOIN reservation_rooms rr ON rr.reservation_id = r.reservation_id
JOIN rooms rm ON rm.room_id = rr.room_id
ORDER BY r.check_in_date, r.reservation_number, rm.room_number;

\echo '5. Reservation overview from the view'
SELECT reservation_id, customer_name, check_in_date, check_out_date,
       nights, room_count, room_numbers, status
FROM v_reservation_details
ORDER BY check_in_date, reservation_id;

\echo '6. Invoice totals and balances from the view'
SELECT invoice_number, reservation_id, subtotal, tax_amount, total_amount,
       amount_paid, balance_due, payment_status
FROM v_invoice_summary
ORDER BY invoice_id;

\echo '7. Payments with invoice, reservation, and recording employee (JOIN)'
SELECT
    p.payment_id,
    i.invoice_number,
    r.reservation_number,
    e.first_name || ' ' || e.last_name AS recorded_by,
    p.amount,
    p.payment_method,
    p.status,
    p.paid_at,
    p.transaction_reference
FROM payments p
JOIN invoices i ON i.invoice_id = p.invoice_id
JOIN reservations r ON r.reservation_id = i.reservation_id
JOIN employees e ON e.employee_id = p.recorded_by_employee_id
ORDER BY p.paid_at, p.payment_id;

\echo '8. Room count and average rate by room type (GROUP BY and HAVING)'
SELECT
    rt.type_name,
    COUNT(rm.room_id) AS room_count,
    ROUND(AVG(rt.base_rate), 2) AS average_base_rate
FROM room_types rt
JOIN rooms rm ON rm.room_type_id = rt.room_type_id
GROUP BY rt.room_type_id, rt.type_name
HAVING COUNT(rm.room_id) >= 2
ORDER BY room_count DESC, rt.type_name;

\echo '9. Completed revenue by month (aggregate and GROUP BY)'
SELECT
    DATE_TRUNC('month', paid_at)::DATE AS revenue_month,
    SUM(amount) AS completed_revenue,
    COUNT(*) AS completed_payment_count
FROM payments
WHERE status = 'Completed'
GROUP BY DATE_TRUNC('month', paid_at)
HAVING SUM(amount) > 0
ORDER BY revenue_month;

\echo '10. Guests with at least one reservation (subquery)'
SELECT guest_id, first_name, last_name
FROM guests
WHERE guest_id IN (
    SELECT guest_id
    FROM reservations
)
ORDER BY guest_id;

\echo '11. Invoices with a balance above the average balance (subquery)'
SELECT invoice_number, reservation_id, balance_due
FROM v_invoice_summary
WHERE balance_due > (
    SELECT AVG(balance_due)
    FROM v_invoice_summary
)
ORDER BY balance_due DESC;

\echo '12. UPDATE example: the change is rolled back, so demo data is unchanged'
BEGIN;
UPDATE guests
SET phone = '+201100000299'
WHERE national_id = 'DEMO-CUST-005';
SELECT national_id, phone
FROM guests
WHERE national_id = 'DEMO-CUST-005';
ROLLBACK;

\echo '13. DELETE example: removal is rolled back, so the service request remains'
BEGIN;
SELECT r.reservation_number, s.service_name, rs.status
FROM reservation_services rs
JOIN reservations r ON r.reservation_id = rs.reservation_id
JOIN services s ON s.service_id = rs.service_id
WHERE r.reservation_number = 'RSV-DEMO-0003';

DELETE FROM reservation_services rs
USING reservations r, services s
WHERE rs.reservation_id = r.reservation_id
  AND rs.service_id = s.service_id
  AND r.reservation_number = 'RSV-DEMO-0003'
  AND s.service_name = 'Airport Transfer'
  AND rs.status = 'Requested';
SELECT r.reservation_number, s.service_name, rs.status
FROM reservation_services rs
JOIN reservations r ON r.reservation_id = rs.reservation_id
JOIN services s ON s.service_id = rs.service_id
WHERE r.reservation_number = 'RSV-DEMO-0003';
ROLLBACK;

\echo 'The service request is restored after ROLLBACK'
SELECT r.reservation_number, s.service_name, rs.status
FROM reservation_services rs
JOIN reservations r ON r.reservation_id = rs.reservation_id
JOIN services s ON s.service_id = rs.service_id
WHERE r.reservation_number = 'RSV-DEMO-0003';

\echo '14. COMMIT example: persist one pending payment attempt only once'
BEGIN;
INSERT INTO payments
    (invoice_id, recorded_by_employee_id, amount, payment_method,
     status, transaction_reference)
SELECT i.invoice_id, e.employee_id, 50.00, 'Cash',
       'Pending', 'DEMO-PHASE6-PENDING-0001'
FROM reservations r
JOIN invoices i ON i.reservation_id = r.reservation_id
JOIN employees e ON e.email = 'nour.ibrahim@example.com'
WHERE r.reservation_number = 'RSV-DEMO-0005'
  AND NOT EXISTS (
      SELECT 1
      FROM payments existing
      WHERE existing.transaction_reference = 'DEMO-PHASE6-PENDING-0001'
  );
COMMIT;

\echo 'Pending payment attempts are recorded, but do not count as collected revenue.'
