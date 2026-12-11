\set ON_ERROR_STOP on

-- Apply only after migration 0008. This migration is additive and is not
-- applied automatically by the application or build.

ALTER TABLE employees
    ADD COLUMN password_hash TEXT,
    ADD COLUMN hotel_id INTEGER;

ALTER TABLE employees
    ADD CONSTRAINT fk_employees_hotel
    FOREIGN KEY (hotel_id) REFERENCES hotels (hotel_id)
    ON DELETE RESTRICT;

CREATE INDEX idx_employees_hotel
    ON employees (hotel_id)
    WHERE hotel_id IS NOT NULL;

INSERT INTO roles (role_name, description)
VALUES ('Admin', 'Manages operations and employees within one assigned hotel.')
ON CONFLICT (role_name) DO NOTHING;

CREATE TABLE hotel_guests (
    hotel_id INTEGER NOT NULL,
    guest_id INTEGER NOT NULL,
    created_at TIMESTAMP NOT NULL DEFAULT NOW(),
    CONSTRAINT pk_hotel_guests PRIMARY KEY (hotel_id, guest_id),
    CONSTRAINT fk_hotel_guests_hotel
        FOREIGN KEY (hotel_id) REFERENCES hotels (hotel_id)
        ON DELETE CASCADE,
    CONSTRAINT fk_hotel_guests_guest
        FOREIGN KEY (guest_id) REFERENCES guests (guest_id)
        ON DELETE CASCADE
);

CREATE INDEX idx_hotel_guests_guest
    ON hotel_guests (guest_id, hotel_id);

INSERT INTO hotel_guests (hotel_id, guest_id)
SELECT DISTINCT hotel_id, guest_id
FROM reservations
ON CONFLICT (hotel_id, guest_id) DO NOTHING;

CREATE TABLE IF NOT EXISTS schema_migrations (
    version VARCHAR(32) PRIMARY KEY,
    description TEXT NOT NULL,
    applied_at TIMESTAMP NOT NULL DEFAULT NOW()
);

INSERT INTO schema_migrations (version, description)
VALUES ('0009', 'Add employee authentication and hotel-scoped guest membership')
ON CONFLICT (version) DO NOTHING;
