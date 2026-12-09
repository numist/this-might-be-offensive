-- Widen users.password for password_hash() output: bcrypt is 60 characters,
-- and a wrapped legacy hash ("sha1:" plus bcrypt) is 65. password_hash() may
-- return longer values for future algorithms, hence 255.
-- Additive for the running code, which only reads 40-character sha1 values:
-- run this BEFORE the code deploy. Rewrites the users table, so take a backup
-- first (see DEPLOYING). Safe to run twice.
ALTER TABLE users MODIFY password varchar(255) DEFAULT NULL;
