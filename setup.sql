-- =====================================================================
-- Hotel Management System
-- File: setup.sql
-- Purpose: Build the whole schema in ONE transaction on a new, empty database.
--          If any statement fails, nothing is created (all or nothing).
-- Run once as the database owner from the project root:
--   psql -U hotel_admin -d hotel_db -f setup.sql
-- =====================================================================

\set ON_ERROR_STOP on
SET client_encoding = 'UTF8';
SET client_min_messages = WARNING;

BEGIN;

\echo '>> Creating tables and indexes...'
\ir 02_schema.sql

\echo '>> Creating views...'
\ir 03_views.sql

\echo '>> Creating functions and triggers...'
\ir 04_functions_triggers.sql

\echo '>> Applying the multi-hotel and guests migration...'
\ir database/migrations/0008_multi_hotel_guests.sql

COMMIT;

\echo '>> Done. Hotel database schema created successfully.'
