-- =====================================================================
-- Hotel Management System
-- File: 01_create_database.sql
-- Purpose: Create the application user (role) and the database.
-- Run as: the "postgres" superuser
--   psql -U postgres -f 01_create_database.sql
-- =====================================================================

\set ON_ERROR_STOP on

-- Preserve existing databases and roles. Set a password separately with:
--   psql -U postgres -d postgres
--   \password hotel_admin
SELECT 'CREATE ROLE hotel_admin WITH LOGIN'
WHERE NOT EXISTS (SELECT 1 FROM pg_roles WHERE rolname = 'hotel_admin')
\gexec

-- The database is owned by hotel_admin, who will create the application
-- schema. CREATE DATABASE must run outside a transaction.
SELECT 'CREATE DATABASE hotel_db WITH OWNER = hotel_admin ENCODING = ''UTF8'' TEMPLATE = template0'
WHERE NOT EXISTS (SELECT 1 FROM pg_database WHERE datname = 'hotel_db')
\gexec

COMMENT ON DATABASE hotel_db IS 'Hotel Management System - university database project';
