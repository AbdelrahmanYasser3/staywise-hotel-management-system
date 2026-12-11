-- =====================================================================
-- Hotel Management System
-- File: 02_schema.sql
-- Purpose: Create all 11 tables with their keys and constraints,
--          plus the indexes used by searches and joins.
-- Run as: hotel_admin, connected to hotel_db (see setup.sql)
-- =====================================================================

-- ---------------------------------------------------------------------
-- 1. roles: employee roles (Manager, Receptionist, Accountant, ...)
-- ---------------------------------------------------------------------
CREATE TABLE roles (
    role_id      SERIAL       PRIMARY KEY,
    role_name    VARCHAR(50)  NOT NULL UNIQUE,
    description  TEXT
);

-- ---------------------------------------------------------------------
-- 2. employees: hotel staff; each employee has exactly one role
-- ---------------------------------------------------------------------
CREATE TABLE employees (
    employee_id  SERIAL        PRIMARY KEY,
    first_name   VARCHAR(50)   NOT NULL,
    last_name    VARCHAR(50)   NOT NULL,
    email        VARCHAR(100)  NOT NULL UNIQUE,
    phone        VARCHAR(20)   NOT NULL,
    role_id      INT           NOT NULL,
    hire_date    DATE          NOT NULL DEFAULT CURRENT_DATE,
    is_active    BOOLEAN       NOT NULL DEFAULT TRUE,

    CONSTRAINT fk_employees_role
        FOREIGN KEY (role_id) REFERENCES roles (role_id)
        ON DELETE RESTRICT,
    CONSTRAINT chk_employees_email
        CHECK (email LIKE '%_@_%._%')
);

-- ---------------------------------------------------------------------
-- 3. customers: hotel guests
-- ---------------------------------------------------------------------
CREATE TABLE customers (
    customer_id    SERIAL        PRIMARY KEY,
    first_name     VARCHAR(50)   NOT NULL,
    last_name      VARCHAR(50)   NOT NULL,
    national_id    VARCHAR(20)   NOT NULL UNIQUE,   -- national ID or passport
    email          VARCHAR(100)  UNIQUE,            -- optional
    phone          VARCHAR(20)   NOT NULL,
    nationality    VARCHAR(50),
    date_of_birth  DATE,
    address        TEXT,
    created_at     TIMESTAMP     NOT NULL DEFAULT NOW(),

    CONSTRAINT chk_customers_email
        CHECK (email IS NULL OR email LIKE '%_@_%._%'),
    CONSTRAINT chk_customers_dob
        CHECK (date_of_birth IS NULL OR date_of_birth < CURRENT_DATE)
);

-- ---------------------------------------------------------------------
-- 4. room_types: price and capacity are defined once per type
-- ---------------------------------------------------------------------
CREATE TABLE room_types (
    room_type_id     SERIAL         PRIMARY KEY,
    type_name        VARCHAR(50)    NOT NULL UNIQUE,
    description      TEXT,
    base_rate        NUMERIC(10,2)  NOT NULL,
    capacity         SMALLINT       NOT NULL,

    CONSTRAINT chk_room_types_price     CHECK (base_rate > 0),
    CONSTRAINT chk_room_types_occupancy CHECK (capacity > 0)
);

-- ---------------------------------------------------------------------
-- 5. rooms: operational status is separate from date-based availability
-- ---------------------------------------------------------------------
CREATE TABLE rooms (
    room_id            SERIAL       PRIMARY KEY,
    room_number        VARCHAR(10)  NOT NULL UNIQUE,
    floor              SMALLINT     NOT NULL,
    room_type_id       INT          NOT NULL,
    operational_status VARCHAR(20)  NOT NULL DEFAULT 'Ready',

    CONSTRAINT fk_rooms_room_type
        FOREIGN KEY (room_type_id) REFERENCES room_types (room_type_id)
        ON DELETE RESTRICT,
    CONSTRAINT chk_rooms_floor  CHECK (floor >= 0),
    CONSTRAINT chk_rooms_operational_status
        CHECK (operational_status IN ('Ready', 'Cleaning', 'Maintenance', 'Out of Service'))
);

-- ---------------------------------------------------------------------
-- 6. reservations: who booked, for which dates, and the booking state
-- ---------------------------------------------------------------------
CREATE SEQUENCE reservation_number_seq START 1;

CREATE TABLE reservations (
    reservation_id        SERIAL       PRIMARY KEY,
    reservation_number    VARCHAR(20)  NOT NULL UNIQUE
        DEFAULT ('RSV-' || LPAD(nextval('reservation_number_seq')::TEXT, 6, '0')),
    customer_id           INT          NOT NULL,
    created_by_employee_id INT         NOT NULL,
    check_in_date         DATE         NOT NULL,
    check_out_date        DATE         NOT NULL,
    num_guests            SMALLINT     NOT NULL,
    status                VARCHAR(20)  NOT NULL DEFAULT 'Pending',
    notes                 TEXT,
    created_at            TIMESTAMP    NOT NULL DEFAULT NOW(),

    CONSTRAINT fk_reservations_customer
        FOREIGN KEY (customer_id) REFERENCES customers (customer_id)
        ON DELETE RESTRICT,
    CONSTRAINT fk_reservations_employee
        FOREIGN KEY (created_by_employee_id) REFERENCES employees (employee_id)
        ON DELETE RESTRICT,
    CONSTRAINT chk_reservations_dates  CHECK (check_out_date > check_in_date),
    CONSTRAINT chk_reservations_guests CHECK (num_guests > 0),
    CONSTRAINT chk_reservations_status
        CHECK (status IN ('Pending', 'Confirmed', 'Checked-in', 'Checked-out', 'Cancelled'))
);

ALTER SEQUENCE reservation_number_seq OWNED BY reservations.reservation_number;

-- ---------------------------------------------------------------------
-- 7. reservation_rooms: junction table (reservations M:N rooms)
--    The rate is a snapshot of the price at booking time.
-- ---------------------------------------------------------------------
CREATE TABLE reservation_rooms (
    reservation_id       INT            NOT NULL,
    room_id              INT            NOT NULL,
    nightly_rate_at_booking NUMERIC(10,2) NOT NULL,
    guests_in_room       SMALLINT       NOT NULL DEFAULT 1,

    CONSTRAINT pk_reservation_rooms PRIMARY KEY (reservation_id, room_id),
    CONSTRAINT fk_resrooms_reservation
        FOREIGN KEY (reservation_id) REFERENCES reservations (reservation_id)
        ON DELETE CASCADE,
    CONSTRAINT fk_resrooms_room
        FOREIGN KEY (room_id) REFERENCES rooms (room_id)
        ON DELETE RESTRICT,
    CONSTRAINT chk_resrooms_price CHECK (nightly_rate_at_booking >= 0),
    CONSTRAINT chk_resrooms_guests CHECK (guests_in_room > 0)
);

-- ---------------------------------------------------------------------
-- 8. services: extra services the hotel sells
-- ---------------------------------------------------------------------
CREATE TABLE services (
    service_id    SERIAL         PRIMARY KEY,
    service_name  VARCHAR(100)   NOT NULL UNIQUE,
    description   TEXT,
    current_price NUMERIC(10,2)  NOT NULL,
    is_active     BOOLEAN        NOT NULL DEFAULT TRUE,

    CONSTRAINT chk_services_price CHECK (current_price >= 0)
);

-- ---------------------------------------------------------------------
-- 9. reservation_services: junction table (reservations M:N services)
--    Surrogate PK, because the same service can be ordered many times.
-- ---------------------------------------------------------------------
CREATE TABLE reservation_services (
    reservation_service_id  SERIAL         PRIMARY KEY,
    reservation_id          INT            NOT NULL,
    service_id              INT            NOT NULL,
    quantity                SMALLINT       NOT NULL DEFAULT 1,
    unit_price_at_request   NUMERIC(10,2)  NOT NULL,
    requested_at            TIMESTAMP      NOT NULL DEFAULT NOW(),
    status                  VARCHAR(20)    NOT NULL DEFAULT 'Requested',

    CONSTRAINT fk_resservices_reservation
        FOREIGN KEY (reservation_id) REFERENCES reservations (reservation_id)
        ON DELETE CASCADE,
    CONSTRAINT fk_resservices_service
        FOREIGN KEY (service_id) REFERENCES services (service_id)
        ON DELETE RESTRICT,
    CONSTRAINT chk_resservices_quantity CHECK (quantity > 0),
    CONSTRAINT chk_resservices_price    CHECK (unit_price_at_request >= 0),
    CONSTRAINT chk_resservices_status
        CHECK (status IN ('Requested', 'In Progress', 'Completed', 'Cancelled'))
);

-- ---------------------------------------------------------------------
-- 10. invoices: one invoice per reservation (1:1 through UNIQUE FK).
--     No total column: totals are computed in the v_invoice_summary view.
-- ---------------------------------------------------------------------
CREATE SEQUENCE invoice_number_seq START 1;

CREATE TABLE invoices (
    invoice_id       SERIAL         PRIMARY KEY,
    reservation_id   INT            NOT NULL UNIQUE,
    invoice_number   VARCHAR(20)    NOT NULL UNIQUE
        DEFAULT ('INV-' || LPAD(nextval('invoice_number_seq')::TEXT, 6, '0')),
    issued_at        TIMESTAMP      NOT NULL DEFAULT NOW(),
    tax_rate         NUMERIC(5,2)   NOT NULL DEFAULT 14.00,   -- Egypt VAT
    discount_amount  NUMERIC(10,2)  NOT NULL DEFAULT 0,
    status           VARCHAR(20)    NOT NULL DEFAULT 'Open',

    CONSTRAINT fk_invoices_reservation
        FOREIGN KEY (reservation_id) REFERENCES reservations (reservation_id)
        ON DELETE RESTRICT,
    CONSTRAINT chk_invoices_tax      CHECK (tax_rate BETWEEN 0 AND 100),
    CONSTRAINT chk_invoices_discount CHECK (discount_amount >= 0),
    CONSTRAINT chk_invoices_status
        CHECK (status IN ('Open', 'Finalized', 'Void'))
);

ALTER SEQUENCE invoice_number_seq OWNED BY invoices.invoice_number;

-- ---------------------------------------------------------------------
-- 11. payments: one invoice can be paid in several payments
-- ---------------------------------------------------------------------
CREATE TABLE payments (
    payment_id                SERIAL         PRIMARY KEY,
    invoice_id                INT            NOT NULL,
    recorded_by_employee_id   INT            NOT NULL,
    amount                    NUMERIC(10,2)  NOT NULL,
    payment_method            VARCHAR(20)    NOT NULL,
    status                    VARCHAR(20)    NOT NULL DEFAULT 'Completed',
    paid_at                   TIMESTAMP      NOT NULL DEFAULT NOW(),
    transaction_reference     VARCHAR(50),

    CONSTRAINT fk_payments_invoice
        FOREIGN KEY (invoice_id) REFERENCES invoices (invoice_id)
        ON DELETE RESTRICT,
    CONSTRAINT fk_payments_employee
        FOREIGN KEY (recorded_by_employee_id) REFERENCES employees (employee_id)
        ON DELETE RESTRICT,
    CONSTRAINT chk_payments_amount CHECK (amount > 0),
    CONSTRAINT chk_payments_method
        CHECK (payment_method IN ('Cash', 'Credit Card', 'Debit Card', 'Bank Transfer')),
    CONSTRAINT chk_payments_status
        CHECK (status IN ('Completed', 'Pending', 'Failed', 'Refunded'))
);

-- =====================================================================
-- Indexes
-- PRIMARY KEY and UNIQUE already create indexes automatically.
-- PostgreSQL does NOT index foreign keys automatically, so we add
-- indexes on the foreign keys used in joins and on search columns.
-- =====================================================================
CREATE INDEX idx_employees_role            ON employees (role_id);
CREATE INDEX idx_rooms_room_type           ON rooms (room_type_id);
CREATE INDEX idx_reservations_customer     ON reservations (customer_id);
CREATE INDEX idx_reservations_employee     ON reservations (created_by_employee_id);
CREATE INDEX idx_reservations_dates        ON reservations (check_in_date, check_out_date);
CREATE INDEX idx_reservations_status       ON reservations (status);
CREATE INDEX idx_resrooms_room             ON reservation_rooms (room_id);
CREATE INDEX idx_resservices_reservation   ON reservation_services (reservation_id);
CREATE INDEX idx_resservices_service       ON reservation_services (service_id);
CREATE INDEX idx_payments_invoice          ON payments (invoice_id);
CREATE INDEX idx_payments_employee         ON payments (recorded_by_employee_id);
CREATE INDEX idx_customers_name            ON customers (last_name, first_name);
CREATE INDEX idx_customers_phone           ON customers (phone);
