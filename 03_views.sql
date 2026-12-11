-- =====================================================================
-- Hotel Management System
-- File: 03_views.sql
-- Purpose: Views for derived data (totals, balances, nights) so these
--          values are computed, never stored (keeps the design in 3NF).
-- Run as: hotel_admin, connected to hotel_db (see setup.sql)
-- =====================================================================

-- ---------------------------------------------------------------------
-- v_invoice_summary
-- One row per invoice with every amount computed from the snapshots:
--   rooms_total    = SUM(nightly_rate_at_booking * nights) over booked rooms
--   services_total = SUM(quantity * unit_price_at_request) over active requests
--   taxable        = rooms_total + services_total - discount (never < 0)
--   total_amount   = taxable + tax
--   balance_due    = total_amount - amount_paid
-- ---------------------------------------------------------------------
CREATE OR REPLACE VIEW v_invoice_summary AS
SELECT
    b.invoice_id,
    b.invoice_number,
    b.reservation_id,
    b.issued_at,
    b.status,
    b.rooms_total,
    b.services_total,
    b.rooms_total + b.services_total                                    AS subtotal,
    b.discount_amount,
    b.tax_rate,
    ROUND(b.taxable * b.tax_rate / 100, 2)                              AS tax_amount,
    b.taxable + ROUND(b.taxable * b.tax_rate / 100, 2)                  AS total_amount,
    b.amount_paid,
    b.taxable + ROUND(b.taxable * b.tax_rate / 100, 2) - b.amount_paid  AS balance_due,
    CASE
        WHEN b.amount_paid = 0 THEN 'Unpaid'
        WHEN b.amount_paid >= b.taxable + ROUND(b.taxable * b.tax_rate / 100, 2) THEN 'Paid'
        ELSE 'Partially Paid'
    END                                                                 AS payment_status
FROM (
    SELECT
        i.invoice_id,
        i.invoice_number,
        i.reservation_id,
        i.issued_at,
        i.status,
        i.discount_amount,
        i.tax_rate,
        COALESCE(rt.rooms_total, 0)                                     AS rooms_total,
        COALESCE(st.services_total, 0)                                  AS services_total,
        GREATEST(COALESCE(rt.rooms_total, 0)
                 + COALESCE(st.services_total, 0)
                 - i.discount_amount, 0)                                AS taxable,
        COALESCE(pt.amount_paid, 0)                                     AS amount_paid
    FROM invoices i
    LEFT JOIN (
        SELECT rr.reservation_id,
               SUM(rr.nightly_rate_at_booking * (r.check_out_date - r.check_in_date)) AS rooms_total
        FROM reservation_rooms rr
        JOIN reservations r ON r.reservation_id = rr.reservation_id
        GROUP BY rr.reservation_id
    ) rt ON rt.reservation_id = i.reservation_id
    LEFT JOIN (
        SELECT reservation_id, SUM(quantity * unit_price_at_request) AS services_total
        FROM reservation_services
        WHERE status <> 'Cancelled'
        GROUP BY reservation_id
    ) st ON st.reservation_id = i.reservation_id
    LEFT JOIN (
        SELECT invoice_id, SUM(amount) AS amount_paid
        FROM payments
        WHERE status = 'Completed'
        GROUP BY invoice_id
    ) pt ON pt.invoice_id = i.invoice_id
) b;

-- ---------------------------------------------------------------------
-- v_reservation_details
-- Reservation with customer name, employee name, nights and its rooms.
-- Used by the reservations list in the API and the dashboard.
-- ---------------------------------------------------------------------
CREATE OR REPLACE VIEW v_reservation_details AS
SELECT
    r.reservation_id,
    r.customer_id,
    c.first_name || ' ' || c.last_name                    AS customer_name,
    c.phone                                               AS customer_phone,
    r.created_by_employee_id,
    e.first_name || ' ' || e.last_name                    AS employee_name,
    r.check_in_date,
    r.check_out_date,
    r.check_out_date - r.check_in_date                    AS nights,
    r.num_guests,
    r.status,
    COUNT(rr.room_id)                                     AS room_count,
    STRING_AGG(rm.room_number, ', ' ORDER BY rm.room_number) AS room_numbers,
    r.notes,
    r.created_at
FROM reservations r
JOIN customers c          ON c.customer_id = r.customer_id
JOIN employees e          ON e.employee_id = r.created_by_employee_id
LEFT JOIN reservation_rooms rr ON rr.reservation_id = r.reservation_id
LEFT JOIN rooms rm        ON rm.room_id = rr.room_id
GROUP BY r.reservation_id, c.customer_id, e.employee_id;

-- ---------------------------------------------------------------------
-- v_room_details
-- Each room with its type name, current price and capacity.
-- ---------------------------------------------------------------------
CREATE OR REPLACE VIEW v_room_details AS
SELECT
    rm.room_id,
    rm.room_number,
    rm.floor,
    rm.operational_status,
    rt.room_type_id,
    rt.type_name,
    rt.base_rate,
    rt.capacity
FROM rooms rm
JOIN room_types rt ON rt.room_type_id = rm.room_type_id;
