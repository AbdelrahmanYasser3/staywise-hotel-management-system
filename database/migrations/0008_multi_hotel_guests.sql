\set ON_ERROR_STOP on

-- Apply once after 02_schema.sql, 03_views.sql, and 04_functions_triggers.sql.
-- Use psql --single-transaction so a failed migration leaves the schema intact.

CREATE TABLE hotels (
    hotel_id       SERIAL       PRIMARY KEY,
    hotel_code     VARCHAR(20)  NOT NULL UNIQUE,
    hotel_name     VARCHAR(120) NOT NULL,
    address        TEXT         NOT NULL,
    city           VARCHAR(80)  NOT NULL,
    country        VARCHAR(80)  NOT NULL,
    phone          VARCHAR(20),
    email          VARCHAR(100),
    is_active      BOOLEAN      NOT NULL DEFAULT TRUE,
    created_at     TIMESTAMP    NOT NULL DEFAULT NOW(),
    CONSTRAINT chk_hotels_code CHECK (hotel_code ~ '^[A-Z0-9][A-Z0-9_-]{1,19}$'),
    CONSTRAINT chk_hotels_email CHECK (email IS NULL OR email LIKE '%_@_%._%')
);

INSERT INTO hotels
    (hotel_id, hotel_code, hotel_name, address, city, country)
VALUES
    (1, 'LEGACY', 'Legacy Hotel', 'Address to be updated', 'Unknown', 'Unknown')
ON CONFLICT (hotel_id) DO NOTHING;

SELECT setval(
    pg_get_serial_sequence('hotels', 'hotel_id'),
    (SELECT MAX(hotel_id) FROM hotels),
    TRUE
);

ALTER TABLE rooms ADD COLUMN hotel_id INTEGER;
UPDATE rooms SET hotel_id = 1 WHERE hotel_id IS NULL;
ALTER TABLE rooms ALTER COLUMN hotel_id SET DEFAULT 1;
ALTER TABLE rooms ALTER COLUMN hotel_id SET NOT NULL;
ALTER TABLE rooms
    ADD CONSTRAINT fk_rooms_hotel
    FOREIGN KEY (hotel_id) REFERENCES hotels (hotel_id)
    ON DELETE RESTRICT;
ALTER TABLE rooms
    ADD CONSTRAINT uq_rooms_hotel_room UNIQUE (hotel_id, room_id);

ALTER TABLE reservations RENAME COLUMN customer_id TO guest_id;
ALTER TABLE customers RENAME TO guests;
ALTER TABLE guests RENAME COLUMN customer_id TO guest_id;

ALTER TABLE reservations ADD COLUMN hotel_id INTEGER;
UPDATE reservations SET hotel_id = 1 WHERE hotel_id IS NULL;
ALTER TABLE reservations ALTER COLUMN hotel_id SET DEFAULT 1;
ALTER TABLE reservations ALTER COLUMN hotel_id SET NOT NULL;
ALTER TABLE reservations
    ADD CONSTRAINT fk_reservations_hotel
    FOREIGN KEY (hotel_id) REFERENCES hotels (hotel_id)
    ON DELETE RESTRICT;
ALTER TABLE reservations
    ADD CONSTRAINT uq_reservations_hotel_reservation
    UNIQUE (hotel_id, reservation_id);

ALTER TABLE reservation_rooms ADD COLUMN hotel_id INTEGER;
UPDATE reservation_rooms rr
SET hotel_id = r.hotel_id
FROM reservations r
WHERE r.reservation_id = rr.reservation_id
  AND rr.hotel_id IS NULL;
ALTER TABLE reservation_rooms ALTER COLUMN hotel_id SET DEFAULT 1;
ALTER TABLE reservation_rooms ALTER COLUMN hotel_id SET NOT NULL;
ALTER TABLE reservation_rooms
    ADD CONSTRAINT fk_reservation_rooms_hotel
    FOREIGN KEY (hotel_id) REFERENCES hotels (hotel_id)
    ON DELETE RESTRICT;
ALTER TABLE reservation_rooms
    ADD CONSTRAINT fk_reservation_rooms_reservation_hotel
    FOREIGN KEY (hotel_id, reservation_id)
    REFERENCES reservations (hotel_id, reservation_id)
    ON DELETE CASCADE;
ALTER TABLE reservation_rooms
    ADD CONSTRAINT fk_reservation_rooms_room_hotel
    FOREIGN KEY (hotel_id, room_id)
    REFERENCES rooms (hotel_id, room_id)
    ON DELETE RESTRICT;

CREATE INDEX idx_rooms_hotel ON rooms (hotel_id);
CREATE INDEX idx_reservations_hotel_dates
    ON reservations (hotel_id, check_in_date, check_out_date);
CREATE INDEX idx_reservation_rooms_hotel ON reservation_rooms (hotel_id);

CREATE VIEW customers AS
SELECT
    guest_id AS customer_id,
    first_name,
    last_name,
    national_id,
    email,
    phone,
    nationality,
    date_of_birth,
    address,
    created_at
FROM guests;

CREATE OR REPLACE VIEW v_room_details AS
SELECT
    rm.room_id,
    rm.room_number,
    rm.floor,
    rm.operational_status,
    rt.room_type_id,
    rt.type_name,
    rt.base_rate,
    rt.capacity,
    rm.hotel_id
FROM rooms rm
JOIN room_types rt ON rt.room_type_id = rm.room_type_id;

CREATE OR REPLACE VIEW v_reservation_details AS
SELECT
    r.reservation_id,
    r.guest_id AS customer_id,
    c.first_name || ' ' || c.last_name AS customer_name,
    c.phone AS customer_phone,
    r.created_by_employee_id,
    e.first_name || ' ' || e.last_name AS employee_name,
    r.check_in_date,
    r.check_out_date,
    r.check_out_date - r.check_in_date AS nights,
    r.num_guests,
    r.status,
    COUNT(rr.room_id) AS room_count,
    STRING_AGG(rm.room_number, ', ' ORDER BY rm.room_number) AS room_numbers,
    r.notes,
    r.created_at,
    r.hotel_id
FROM reservations r
JOIN guests c ON c.guest_id = r.guest_id
JOIN employees e ON e.employee_id = r.created_by_employee_id
LEFT JOIN reservation_rooms rr ON rr.reservation_id = r.reservation_id
LEFT JOIN rooms rm ON rm.room_id = rr.room_id
GROUP BY r.reservation_id, c.guest_id, e.employee_id;

CREATE OR REPLACE FUNCTION fn_available_rooms_by_hotel(
    p_hotel_id  INT,
    p_check_in  DATE,
    p_check_out DATE
)
RETURNS TABLE (
    room_id     INT,
    room_number VARCHAR,
    floor       SMALLINT,
    type_name   VARCHAR,
    base_rate   NUMERIC,
    capacity    SMALLINT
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
    WHERE v.hotel_id = p_hotel_id
      AND v.operational_status = 'Ready'
      AND NOT EXISTS (
          SELECT 1
          FROM reservation_rooms rr
          JOIN reservations r ON r.reservation_id = rr.reservation_id
          WHERE rr.room_id = v.room_id
            AND rr.hotel_id = p_hotel_id
            AND r.status <> 'Cancelled'
            AND daterange(r.check_in_date, r.check_out_date)
                && daterange(p_check_in, p_check_out)
      )
    ORDER BY v.room_number;
END;
$$ LANGUAGE plpgsql;

CREATE TABLE IF NOT EXISTS schema_migrations (
    version      VARCHAR(32) PRIMARY KEY,
    description  TEXT        NOT NULL,
    applied_at   TIMESTAMP   NOT NULL DEFAULT NOW()
);

INSERT INTO schema_migrations (version, description)
VALUES ('0008', 'Add hotels, guest naming, and hotel-scoped reservations')
ON CONFLICT (version) DO NOTHING;
