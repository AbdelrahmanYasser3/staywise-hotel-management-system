-- =====================================================================
-- Hotel Management System
-- File: 06_sample_data.sql
-- Purpose: Insert fictional, repeatable demonstration data.
-- Run as: hotel_admin, connected to hotel_db
--   psql -U hotel_admin -d hotel_db -f 06_sample_data.sql
-- =====================================================================

\set ON_ERROR_STOP on
SET client_encoding = 'UTF8';

BEGIN;

INSERT INTO roles (role_name, description) VALUES
    ('Manager', 'Oversees hotel operations and staff.'),
    ('Receptionist', 'Manages guests, rooms, and reservations.'),
    ('Accountant', 'Records payments and reviews invoices.'),
    ('Service Staff', 'Coordinates additional guest services.')
ON CONFLICT (role_name) DO NOTHING;

INSERT INTO employees (first_name, last_name, email, phone, role_id) VALUES
    ('Mariam', 'Hassan', 'mariam.hassan@example.com', '+201000000101',
     (SELECT role_id FROM roles WHERE role_name = 'Manager')),
    ('Omar', 'Saleh', 'omar.saleh@example.com', '+201000000102',
     (SELECT role_id FROM roles WHERE role_name = 'Receptionist')),
    ('Nour', 'Ibrahim', 'nour.ibrahim@example.com', '+201000000103',
     (SELECT role_id FROM roles WHERE role_name = 'Accountant')),
    ('Youssef', 'Kamal', 'youssef.kamal@example.com', '+201000000104',
     (SELECT role_id FROM roles WHERE role_name = 'Service Staff'))
ON CONFLICT (email) DO NOTHING;

INSERT INTO guests
    (first_name, last_name, national_id, email, phone, nationality)
VALUES
    ('Lina', 'Farouk', 'DEMO-CUST-001', 'lina.farouk@example.com', '+201100000201', 'Egyptian'),
    ('Adam', 'Nabil', 'DEMO-CUST-002', 'adam.nabil@example.com', '+201100000202', 'Egyptian'),
    ('Sara', 'Mahmoud', 'DEMO-CUST-003', 'sara.mahmoud@example.com', '+201100000203', 'Egyptian'),
    ('Daniel', 'Morgan', 'DEMO-CUST-004', 'daniel.morgan@example.com', '+447700900204', 'British'),
    ('Maya', 'Adel', 'DEMO-CUST-005', 'maya.adel@example.com', '+201100000205', 'Egyptian')
ON CONFLICT (national_id) DO NOTHING;

INSERT INTO room_types (type_name, description, base_rate, capacity) VALUES
    ('Standard', 'Comfortable room for one or two guests.', 120.00, 2),
    ('Deluxe', 'Larger room with upgraded amenities.', 250.00, 2),
    ('Family', 'Spacious room suitable for families.', 400.00, 4),
    ('Suite', 'Premium suite with a separate living area.', 650.00, 3)
ON CONFLICT (type_name) DO NOTHING;

INSERT INTO rooms (room_number, floor, room_type_id)
SELECT v.room_number, v.floor, rt.room_type_id
FROM (VALUES
    ('101', 1, 'Deluxe'),
    ('102', 1, 'Standard'),
    ('103', 1, 'Standard'),
    ('201', 2, 'Family'),
    ('202', 2, 'Standard'),
    ('203', 2, 'Deluxe'),
    ('301', 3, 'Suite'),
    ('302', 3, 'Family')
) AS v(room_number, floor, type_name)
JOIN room_types rt ON rt.type_name = v.type_name
ON CONFLICT (room_number) DO NOTHING;

INSERT INTO services (service_name, description, current_price) VALUES
    ('Breakfast', 'Breakfast service for one guest.', 200.00),
    ('Laundry', 'Standard laundry service.', 350.00),
    ('Airport Transfer', 'One-way transfer to or from the airport.', 900.00),
    ('Late Checkout', 'Late checkout, subject to availability.', 500.00)
ON CONFLICT (service_name) DO NOTHING;

INSERT INTO reservations
    (reservation_number, guest_id, created_by_employee_id,
     check_in_date, check_out_date, num_guests, status, notes)
SELECT v.reservation_number, c.guest_id, e.employee_id,
       v.check_in_date, v.check_out_date, v.num_guests, v.status, v.notes
FROM (VALUES
    ('RSV-DEMO-0001', 'DEMO-CUST-001', 'omar.saleh@example.com',
     CURRENT_DATE - 20, CURRENT_DATE - 18, 2, 'Checked-out',
     'Completed demonstration stay.'),
    ('RSV-DEMO-0002', 'DEMO-CUST-002', 'omar.saleh@example.com',
     CURRENT_DATE - 1, CURRENT_DATE + 2, 2, 'Checked-in',
     'Current demonstration stay.'),
    ('RSV-DEMO-0003', 'DEMO-CUST-003', 'mariam.hassan@example.com',
     CURRENT_DATE + 5, CURRENT_DATE + 8, 4, 'Confirmed',
     'Future booking with two rooms.'),
    ('RSV-DEMO-0004', 'DEMO-CUST-004', 'omar.saleh@example.com',
     CURRENT_DATE, CURRENT_DATE + 2, 1, 'Cancelled',
     'Cancelled demonstration booking.'),
    ('RSV-DEMO-0005', 'DEMO-CUST-005', 'mariam.hassan@example.com',
     CURRENT_DATE + 12, CURRENT_DATE + 14, 2, 'Pending',
     'Pending demonstration booking.')
) AS v(reservation_number, national_id, employee_email, check_in_date,
       check_out_date, num_guests, status, notes)
JOIN guests c ON c.national_id = v.national_id
JOIN employees e ON e.email = v.employee_email
ON CONFLICT (reservation_number) DO NOTHING;

INSERT INTO reservation_rooms
    (reservation_id, room_id, nightly_rate_at_booking, guests_in_room)
SELECT r.reservation_id, rm.room_id, rt.base_rate, v.guests_in_room
FROM (VALUES
    ('RSV-DEMO-0001', '102', 2),
    ('RSV-DEMO-0002', '101', 2),
    ('RSV-DEMO-0003', '201', 2),
    ('RSV-DEMO-0003', '202', 2),
    ('RSV-DEMO-0004', '101', 1),
    ('RSV-DEMO-0005', '301', 2)
) AS v(reservation_number, room_number, guests_in_room)
JOIN reservations r ON r.reservation_number = v.reservation_number
JOIN rooms rm ON rm.room_number = v.room_number
JOIN room_types rt ON rt.room_type_id = rm.room_type_id
ON CONFLICT (reservation_id, room_id) DO NOTHING;

INSERT INTO reservation_services
    (reservation_id, service_id, quantity, unit_price_at_request, status)
SELECT r.reservation_id, s.service_id, v.quantity, s.current_price, v.status
FROM (VALUES
    ('RSV-DEMO-0001', 'Breakfast', 2, 'Completed'),
    ('RSV-DEMO-0002', 'Laundry', 1, 'Requested'),
    ('RSV-DEMO-0003', 'Airport Transfer', 1, 'Requested')
) AS v(reservation_number, service_name, quantity, status)
JOIN reservations r ON r.reservation_number = v.reservation_number
JOIN services s ON s.service_name = v.service_name
WHERE NOT EXISTS (
    SELECT 1
    FROM reservation_services existing
    WHERE existing.reservation_id = r.reservation_id
      AND existing.service_id = s.service_id
      AND existing.quantity = v.quantity
      AND existing.status = v.status
);

INSERT INTO invoices (reservation_id)
SELECT r.reservation_id
FROM reservations r
WHERE r.reservation_number IN (
    'RSV-DEMO-0001',
    'RSV-DEMO-0002',
    'RSV-DEMO-0003',
    'RSV-DEMO-0005'
)
ON CONFLICT (reservation_id) DO NOTHING;

INSERT INTO payments
    (invoice_id, recorded_by_employee_id, amount, payment_method,
     status, transaction_reference)
SELECT i.invoice_id, e.employee_id, v.amount, v.payment_method,
       v.status, v.transaction_reference
FROM (VALUES
    ('RSV-DEMO-0001', 'nour.ibrahim@example.com', 729.60,
     'Credit Card', 'Completed', 'DEMO-PAY-0001'),
    ('RSV-DEMO-0002', 'nour.ibrahim@example.com', 500.00,
     'Cash', 'Completed', 'DEMO-PAY-0002'),
    ('RSV-DEMO-0003', 'nour.ibrahim@example.com', 250.00,
     'Bank Transfer', 'Pending', 'DEMO-PAY-0003')
) AS v(reservation_number, employee_email, amount, payment_method,
       status, transaction_reference)
JOIN reservations r ON r.reservation_number = v.reservation_number
JOIN invoices i ON i.reservation_id = r.reservation_id
JOIN employees e ON e.email = v.employee_email
WHERE NOT EXISTS (
    SELECT 1 FROM payments p
    WHERE p.transaction_reference = v.transaction_reference
);

COMMIT;

\echo 'Sample data inserted. Run the SELECT queries in Phase 6 to inspect it.'
