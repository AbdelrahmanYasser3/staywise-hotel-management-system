-- =====================================================================
-- Hotel Management System
-- File: 05_test_schema.sql
-- Purpose: Prove that every constraint and trigger works.
--          Each test prints PASS or FAIL.
--          Test data runs inside a transaction that is ROLLED BACK,
--          preserving any data that existed before this test.
-- Run as: hotel_admin
--   psql -U hotel_admin -d hotel_db -f 05_test_schema.sql
-- =====================================================================

\set ON_ERROR_STOP on
SET client_encoding = 'UTF8';

BEGIN;

-- ---------------------------------------------------------------------
-- Minimal test data
-- ---------------------------------------------------------------------
INSERT INTO roles (role_name) VALUES ('Test Receptionist');

INSERT INTO employees (first_name, last_name, email, phone, role_id)
VALUES ('Test', 'Employee', 'test.employee@hotel.com', '01000000000',
        (SELECT role_id FROM roles WHERE role_name = 'Test Receptionist'));

INSERT INTO guests (first_name, last_name, national_id, phone)
VALUES ('Test', 'Customer', 'TEST-0001', '01111111111');

INSERT INTO room_types (type_name, base_rate, capacity)
VALUES ('Test Double', 1000.00, 2);

INSERT INTO rooms (room_number, floor, room_type_id)
SELECT n, 1, (SELECT room_type_id FROM room_types WHERE type_name = 'Test Double')
FROM (VALUES ('T101'), ('T102'), ('T103')) AS v(n);

INSERT INTO services (service_name, current_price) VALUES ('Test Breakfast', 150.00);

-- Helper to create a reservation + its room + its invoice in one call.
CREATE FUNCTION pg_temp.make_reservation(p_room TEXT, p_in DATE, p_out DATE)
RETURNS INT AS $$
DECLARE
    v_id INT;
    v_guest_id INT;
    v_employee_id INT;
BEGIN
    SELECT guest_id INTO v_guest_id
    FROM guests WHERE national_id = 'TEST-0001';
    SELECT employee_id INTO v_employee_id
    FROM employees WHERE email = 'test.employee@hotel.com';

    INSERT INTO reservations (guest_id, created_by_employee_id, check_in_date, check_out_date, num_guests)
    VALUES (v_guest_id, v_employee_id, p_in, p_out, 2)
    RETURNING reservation_id INTO v_id;

    INSERT INTO reservation_rooms (reservation_id, room_id, nightly_rate_at_booking)
    SELECT v_id, rm.room_id, rt.base_rate
    FROM rooms rm JOIN room_types rt ON rt.room_type_id = rm.room_type_id
    WHERE rm.room_number = p_room;

    INSERT INTO invoices (reservation_id) VALUES (v_id);
    RETURN v_id;
END;
$$ LANGUAGE plpgsql;

\echo ''
\echo '=============== CONSTRAINT AND TRIGGER TESTS ==============='

-- Test 1: a normal reservation is accepted
DO $$ BEGIN
    PERFORM pg_temp.make_reservation('T101', '2026-12-20', '2026-12-23');
    RAISE NOTICE 'PASS  1: valid reservation for T101 (Dec 20-23) accepted';
EXCEPTION WHEN OTHERS THEN
    RAISE NOTICE 'FAIL  1: valid reservation rejected: %', SQLERRM;
END $$;

-- Test 2: overlapping booking of the same room is rejected
DO $$ BEGIN
    PERFORM pg_temp.make_reservation('T101', '2026-12-22', '2026-12-25');
    RAISE NOTICE 'FAIL  2: double booking was accepted';
EXCEPTION WHEN exclusion_violation THEN
    RAISE NOTICE 'PASS  2: double booking rejected -> %', SQLERRM;
END $$;

-- Test 3: back-to-back booking (check-in on the previous check-out day) is fine
DO $$ BEGIN
    PERFORM pg_temp.make_reservation('T101', '2026-12-23', '2026-12-25');
    RAISE NOTICE 'PASS  3: back-to-back booking (Dec 23-25) accepted';
EXCEPTION WHEN OTHERS THEN
    RAISE NOTICE 'FAIL  3: back-to-back booking rejected: %', SQLERRM;
END $$;

-- Test 4: a cancelled reservation does not block the room
DO $$
DECLARE v_id INT;
BEGIN
    v_id := pg_temp.make_reservation('T102', '2026-12-20', '2026-12-23');
    UPDATE reservations SET status = 'Cancelled' WHERE reservation_id = v_id;
    PERFORM pg_temp.make_reservation('T102', '2026-12-21', '2026-12-22');
    RAISE NOTICE 'PASS  4: room of a cancelled reservation can be rebooked';
EXCEPTION WHEN OTHERS THEN
    RAISE NOTICE 'FAIL  4: %', SQLERRM;
END $$;

-- Test 5: changing dates into an overlap is rejected
DO $$ BEGIN
    UPDATE reservations SET check_in_date = '2026-12-21'
    WHERE reservation_id = (SELECT rr.reservation_id FROM reservation_rooms rr
                            JOIN rooms rm ON rm.room_id = rr.room_id
                            JOIN reservations r ON r.reservation_id = rr.reservation_id
                            WHERE rm.room_number = 'T101' AND r.check_in_date = '2026-12-23');
    RAISE NOTICE 'FAIL  5: date change into an overlap was accepted';
EXCEPTION WHEN exclusion_violation THEN
    RAISE NOTICE 'PASS  5: date change into an overlap rejected';
END $$;

-- Test 6: check-out must be after check-in
DO $$ BEGIN
    PERFORM pg_temp.make_reservation('T103', '2026-12-20', '2026-12-20');
    RAISE NOTICE 'FAIL  6: zero-night reservation accepted';
EXCEPTION WHEN check_violation THEN
    RAISE NOTICE 'PASS  6: check_out_date <= check_in_date rejected';
END $$;

-- Test 7: invalid status jump (Pending -> Checked-out) is rejected
DO $$ BEGIN
    UPDATE reservations SET status = 'Checked-out'
    WHERE reservation_id = (
        SELECT MIN(r.reservation_id)
        FROM reservations r
        JOIN guests c ON c.guest_id = r.guest_id
        WHERE c.national_id = 'TEST-0001'
    );
    RAISE NOTICE 'FAIL  7: Pending -> Checked-out accepted';
EXCEPTION WHEN check_violation THEN
    RAISE NOTICE 'PASS  7: invalid status change rejected -> %', SQLERRM;
END $$;

-- Test 8: reservation lifecycle does not overwrite room operational status
DO $$
DECLARE
    v_id INT := (
        SELECT MIN(r.reservation_id)
        FROM reservations r
        JOIN guests c ON c.guest_id = r.guest_id
        WHERE c.national_id = 'TEST-0001'
    );
    s1 TEXT; s2 TEXT;
BEGIN
    UPDATE reservations SET status = 'Confirmed'  WHERE reservation_id = v_id;
    UPDATE reservations SET status = 'Checked-in' WHERE reservation_id = v_id;
    SELECT operational_status INTO s1 FROM rooms WHERE room_number = 'T101';
    UPDATE reservations SET status = 'Checked-out' WHERE reservation_id = v_id;
    SELECT operational_status INTO s2 FROM rooms WHERE room_number = 'T101';
    IF s1 = 'Ready' AND s2 = 'Ready' THEN
        RAISE NOTICE 'PASS  8: reservation lifecycle leaves operational status unchanged';
    ELSE
        RAISE NOTICE 'FAIL  8: operational status was % then %', s1, s2;
    END IF;
END $$;

-- Test 9: invoice total is computed correctly
--   3 nights x 1000 + 2 breakfasts x 150 = 3300; +14% tax = 3762.00
DO $$
DECLARE
    v_res INT := (
        SELECT MIN(r.reservation_id)
        FROM reservations r
        JOIN guests c ON c.guest_id = r.guest_id
        WHERE c.national_id = 'TEST-0001'
    );
    v_total NUMERIC;
BEGIN
    INSERT INTO reservation_services (reservation_id, service_id, quantity, unit_price_at_request)
    VALUES (v_res, (SELECT service_id FROM services WHERE service_name = 'Test Breakfast'), 2, 150.00);
    SELECT total_amount INTO v_total FROM v_invoice_summary WHERE reservation_id = v_res;
    IF v_total = 3762.00 THEN
        RAISE NOTICE 'PASS  9: invoice total = % (3000 rooms + 300 services + 14%% tax)', v_total;
    ELSE
        RAISE NOTICE 'FAIL  9: expected 3762.00, got %', v_total;
    END IF;
END $$;

-- Test 10: a partial payment is accepted and the status becomes Partially Paid
DO $$
DECLARE
    v_inv INT := (SELECT i.invoice_id FROM invoices i
                  WHERE i.reservation_id = (
                      SELECT MIN(r.reservation_id)
                      FROM reservations r
                      JOIN guests c ON c.guest_id = r.guest_id
                      WHERE c.national_id = 'TEST-0001'
                  ));
    v_status TEXT;
BEGIN
    INSERT INTO payments (invoice_id, recorded_by_employee_id, amount, payment_method, status)
    VALUES (v_inv, (SELECT employee_id FROM employees WHERE email = 'test.employee@hotel.com'),
            500.00, 'Credit Card', 'Failed');
    SELECT payment_status INTO v_status FROM v_invoice_summary WHERE invoice_id = v_inv;
    IF v_status = 'Unpaid' THEN
        RAISE NOTICE 'PASS 10a: failed payment does not reduce the invoice balance';
    ELSE
        RAISE NOTICE 'FAIL 10a: failed payment changed payment status to %', v_status;
    END IF;

    INSERT INTO payments (invoice_id, recorded_by_employee_id, amount, payment_method)
    VALUES (v_inv, (SELECT employee_id FROM employees WHERE email = 'test.employee@hotel.com'),
            1000.00, 'Cash');
    SELECT payment_status INTO v_status FROM v_invoice_summary WHERE invoice_id = v_inv;
    IF v_status = 'Partially Paid' THEN
        RAISE NOTICE 'PASS 10: deposit of 1000 accepted, invoice is Partially Paid';
    ELSE
        RAISE NOTICE 'FAIL 10: payment status is %', v_status;
    END IF;
END $$;

-- Test 11: overpayment is rejected (balance is 2762, we try 3000)
DO $$ BEGIN
    INSERT INTO payments (invoice_id, recorded_by_employee_id, amount, payment_method)
    VALUES ((SELECT i.invoice_id FROM invoices i
             WHERE i.reservation_id = (
                 SELECT MIN(r.reservation_id)
                 FROM reservations r
                 JOIN guests c ON c.guest_id = r.guest_id
                 WHERE c.national_id = 'TEST-0001'
             )),
            (SELECT employee_id FROM employees WHERE email = 'test.employee@hotel.com'),
            3000.00, 'Credit Card');
    RAISE NOTICE 'FAIL 11: overpayment accepted';
EXCEPTION WHEN check_violation THEN
    RAISE NOTICE 'PASS 11: overpayment rejected -> %', SQLERRM;
END $$;

-- Test 12: a reservation cannot get a second invoice (1:1)
DO $$ BEGIN
    INSERT INTO invoices (reservation_id)
    SELECT MIN(r.reservation_id)
    FROM reservations r
    JOIN guests c ON c.guest_id = r.guest_id
    WHERE c.national_id = 'TEST-0001';
    RAISE NOTICE 'FAIL 12: second invoice accepted';
EXCEPTION WHEN unique_violation THEN
    RAISE NOTICE 'PASS 12: second invoice for the same reservation rejected (1:1)';
END $$;

-- Test 13: a customer with reservations cannot be deleted
DO $$ BEGIN
    DELETE FROM guests WHERE national_id = 'TEST-0001';
    RAISE NOTICE 'FAIL 13: guest with reservations was deleted';
EXCEPTION
    WHEN restrict_violation OR foreign_key_violation THEN
        RAISE NOTICE 'PASS 13: delete of guest with reservations blocked (ON DELETE RESTRICT)';
END $$;

-- Test 14: duplicate national ID is rejected
DO $$ BEGIN
    INSERT INTO guests (first_name, last_name, national_id, phone)
    VALUES ('Dup', 'Customer', 'TEST-0001', '01222222222');
    RAISE NOTICE 'FAIL 14: duplicate national_id accepted';
EXCEPTION WHEN unique_violation THEN
    RAISE NOTICE 'PASS 14: duplicate national_id rejected';
END $$;

-- Test 15: negative or zero room price is rejected
DO $$ BEGIN
    INSERT INTO room_types (type_name, base_rate, capacity) VALUES ('Bad', -50, 2);
    RAISE NOTICE 'FAIL 15: negative price accepted';
EXCEPTION WHEN check_violation THEN
    RAISE NOTICE 'PASS 15: negative price rejected';
END $$;

-- Test 16: invalid room status is rejected
DO $$ BEGIN
    UPDATE rooms SET operational_status = 'Broken' WHERE room_number = 'T103';
    RAISE NOTICE 'FAIL 16: invalid room status accepted';
EXCEPTION WHEN check_violation THEN
    RAISE NOTICE 'PASS 16: invalid room status rejected';
END $$;

-- Test 17: available-rooms search skips booked rooms
DO $$
DECLARE v_rooms TEXT;
BEGIN
    SELECT STRING_AGG(room_number, ',' ORDER BY room_number) INTO v_rooms
    FROM fn_available_rooms('2026-12-21', '2026-12-22')
    WHERE room_number LIKE 'T%';
    IF v_rooms = 'T103' THEN
        RAISE NOTICE 'PASS 17: available rooms for Dec 21-22 = % (T101, T102 booked)', v_rooms;
    ELSE
        RAISE NOTICE 'FAIL 17: available rooms = %', v_rooms;
    END IF;
END $$;

-- Test 18: deleting a reservation cascades to its junction rows
DO $$
DECLARE
    v_id INT;
    v_left INT;
BEGIN
    INSERT INTO reservations (guest_id, created_by_employee_id, check_in_date, check_out_date, num_guests)
    VALUES ((SELECT guest_id FROM guests WHERE national_id = 'TEST-0001'),
            (SELECT employee_id FROM employees WHERE email = 'test.employee@hotel.com'),
            '2027-01-10', '2027-01-12', 1)
    RETURNING reservation_id INTO v_id;
    INSERT INTO reservation_rooms (reservation_id, room_id, nightly_rate_at_booking)
    VALUES (v_id, (SELECT room_id FROM rooms WHERE room_number = 'T103'), 1000);
    DELETE FROM reservations WHERE reservation_id = v_id;
    SELECT COUNT(*) INTO v_left FROM reservation_rooms WHERE reservation_id = v_id;
    IF v_left = 0 THEN
        RAISE NOTICE 'PASS 18: deleting a reservation removed its reservation_rooms rows (CASCADE)';
    ELSE
        RAISE NOTICE 'FAIL 18: % junction rows left', v_left;
    END IF;
END $$;

\echo '============================================================'
\echo 'Test data is rolled back; pre-existing database data is preserved.'

ROLLBACK;
