-- =====================================================================
-- Hotel Management System
-- File: 04_functions_triggers.sql
-- Purpose: Business rules that span more than one table, so a simple
--          CHECK constraint cannot enforce them:
--   1. No overlapping bookings for the same room (double booking).
--   2. Reservation status may only move along the allowed lifecycle.
--   3. Completed payments may not exceed the invoice total.
--   + fn_available_rooms(): rooms free for a given date range.
-- Run as: hotel_admin, connected to hotel_db (see setup.sql)
-- =====================================================================

-- ---------------------------------------------------------------------
-- Helper: raise an error if p_room_id is already booked (by another,
-- non-cancelled reservation) for any night in [p_check_in, p_check_out).
--
-- daterange(a, b) is half-open "[a, b)": the check-out day is free,
-- so a guest can check in on the same day another guest checks out.
-- The && operator means "the two ranges overlap".
--
-- SELECT ... FOR UPDATE locks the room row, so two simultaneous
-- bookings of the same room wait for each other instead of both passing.
-- ---------------------------------------------------------------------
CREATE OR REPLACE FUNCTION fn_assert_room_free(
    p_room_id        INT,
    p_reservation_id INT,
    p_check_in       DATE,
    p_check_out      DATE
) RETURNS VOID AS $$
DECLARE
    v_conflict_id INT;
BEGIN
    PERFORM 1 FROM rooms WHERE room_id = p_room_id FOR UPDATE;

    SELECT r.reservation_id INTO v_conflict_id
    FROM reservation_rooms rr
    JOIN reservations r ON r.reservation_id = rr.reservation_id
    WHERE rr.room_id = p_room_id
      AND rr.reservation_id <> p_reservation_id
      AND r.status <> 'Cancelled'
      AND daterange(r.check_in_date, r.check_out_date)
          && daterange(p_check_in, p_check_out)
    LIMIT 1;

    IF v_conflict_id IS NOT NULL THEN
        RAISE EXCEPTION 'Room % is already booked for these dates (reservation %)',
            (SELECT room_number FROM rooms WHERE room_id = p_room_id), v_conflict_id
            USING ERRCODE = 'exclusion_violation';   -- SQLSTATE 23P01
    END IF;
END;
$$ LANGUAGE plpgsql;

-- ---------------------------------------------------------------------
-- Trigger 1a: check overlap when a room is added to a reservation
-- ---------------------------------------------------------------------
CREATE OR REPLACE FUNCTION trg_fn_reservation_rooms_overlap()
RETURNS TRIGGER AS $$
DECLARE
    v_res reservations%ROWTYPE;
BEGIN
    SELECT * INTO v_res FROM reservations WHERE reservation_id = NEW.reservation_id;

    IF v_res.status <> 'Cancelled' THEN
        PERFORM fn_assert_room_free(NEW.room_id, NEW.reservation_id,
                                    v_res.check_in_date, v_res.check_out_date);
    END IF;

    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER trg_reservation_rooms_overlap
    BEFORE INSERT OR UPDATE ON reservation_rooms
    FOR EACH ROW
    EXECUTE FUNCTION trg_fn_reservation_rooms_overlap();

-- ---------------------------------------------------------------------
-- Trigger 1b + 2: on reservation UPDATE
--   * validate the status transition (lifecycle)
--   * re-check overlap when dates change or a cancelled booking returns
-- Allowed transitions:
--   Pending    -> Confirmed | Cancelled
--   Confirmed  -> Checked-in | Cancelled
--   Checked-in -> Checked-out
--   Checked-out and Cancelled are final.
-- ---------------------------------------------------------------------
CREATE OR REPLACE FUNCTION trg_fn_reservations_update()
RETURNS TRIGGER AS $$
DECLARE
    v_room_id INT;
BEGIN
    IF NEW.status <> OLD.status AND NOT (
           (OLD.status = 'Pending'    AND NEW.status IN ('Confirmed', 'Cancelled'))
        OR (OLD.status = 'Confirmed'  AND NEW.status IN ('Checked-in', 'Cancelled'))
        OR (OLD.status = 'Checked-in' AND NEW.status = 'Checked-out')
    ) THEN
        RAISE EXCEPTION 'Invalid status change: % -> %', OLD.status, NEW.status
            USING ERRCODE = 'check_violation';      -- SQLSTATE 23514
    END IF;

    IF NEW.status <> 'Cancelled'
       AND (NEW.check_in_date  <> OLD.check_in_date
         OR NEW.check_out_date <> OLD.check_out_date) THEN
        FOR v_room_id IN
            SELECT room_id FROM reservation_rooms WHERE reservation_id = NEW.reservation_id
        LOOP
            PERFORM fn_assert_room_free(v_room_id, NEW.reservation_id,
                                        NEW.check_in_date, NEW.check_out_date);
        END LOOP;
    END IF;

    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER trg_reservations_update
    BEFORE UPDATE ON reservations
    FOR EACH ROW
    EXECUTE FUNCTION trg_fn_reservations_update();

-- ---------------------------------------------------------------------
-- Trigger 3: completed payments may not exceed the invoice total,
--            and a voided invoice cannot receive payments.
-- The invoice row is locked (FOR UPDATE) so two payments entered at
-- the same moment cannot both slip past the limit.
-- ---------------------------------------------------------------------
CREATE OR REPLACE FUNCTION trg_fn_check_payment()
RETURNS TRIGGER AS $$
DECLARE
    v_status     VARCHAR(20);
    v_total      NUMERIC(12,2);
    v_paid_other NUMERIC(12,2);
BEGIN
    SELECT status INTO v_status FROM invoices
    WHERE invoice_id = NEW.invoice_id
    FOR UPDATE;

    IF v_status = 'Void' THEN
        RAISE EXCEPTION 'Invoice % is void and cannot receive payments', NEW.invoice_id
            USING ERRCODE = 'check_violation';
    END IF;

    IF NEW.status = 'Completed' THEN
        SELECT total_amount INTO v_total
        FROM v_invoice_summary WHERE invoice_id = NEW.invoice_id;

        SELECT COALESCE(SUM(amount), 0) INTO v_paid_other
        FROM payments
        WHERE invoice_id = NEW.invoice_id
          AND status = 'Completed'
          AND payment_id <> NEW.payment_id;

        IF v_paid_other + NEW.amount > v_total THEN
            RAISE EXCEPTION 'Payment of % exceeds the remaining balance of % on invoice %',
                NEW.amount, v_total - v_paid_other, NEW.invoice_id
                USING ERRCODE = 'check_violation';
        END IF;
    END IF;

    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER trg_check_payment
    BEFORE INSERT OR UPDATE ON payments
    FOR EACH ROW
    EXECUTE FUNCTION trg_fn_check_payment();

-- ---------------------------------------------------------------------
-- fn_available_rooms(check_in, check_out)
-- Rooms with no non-cancelled booking overlapping the requested dates.
-- Rooms under maintenance are excluded.
-- Example: SELECT * FROM fn_available_rooms('2026-12-20', '2026-12-23');
-- ---------------------------------------------------------------------
CREATE OR REPLACE FUNCTION fn_available_rooms(p_check_in DATE, p_check_out DATE)
RETURNS TABLE (
    room_id         INT,
    room_number     VARCHAR,
    floor           SMALLINT,
    type_name       VARCHAR,
    base_rate       NUMERIC,
    capacity        SMALLINT
) AS $$
BEGIN
    IF p_check_out <= p_check_in THEN
        RAISE EXCEPTION 'Check-out date must be after check-in date'
            USING ERRCODE = 'check_violation';
    END IF;

    RETURN QUERY
    SELECT v.room_id, v.room_number, v.floor, v.type_name,
           v.base_rate, v.capacity
    FROM v_room_details v
    WHERE v.operational_status = 'Ready'
      AND NOT EXISTS (
          SELECT 1
          FROM reservation_rooms rr
          JOIN reservations r ON r.reservation_id = rr.reservation_id
          WHERE rr.room_id = v.room_id
            AND r.status <> 'Cancelled'
            AND daterange(r.check_in_date, r.check_out_date)
                && daterange(p_check_in, p_check_out)
      )
    ORDER BY v.room_number;
END;
$$ LANGUAGE plpgsql;
