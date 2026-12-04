-- Round stored maxxer map locations to 0.1 degree (about 10 km), matching what
-- user_add.php and api_setlocation now store. The original precision is
-- discarded and cannot be recovered: take a backup first (see DEPLOYING).
-- Safe to run before or after the code deploy, and safe to run twice.
UPDATE maxxer_locations SET x = ROUND(x, 1), y = ROUND(y, 1), timestamp = timestamp;
