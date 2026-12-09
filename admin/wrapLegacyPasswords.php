<?php
/* wraps every bare sha1 in users.password in bcrypt ("sha1:" plus
 * password_hash() of the sha1), so a leaked users table no longer gives away
 * the passwords of accounts that haven't logged in since logins started
 * upgrading hashes. see the formats in offensive/assets/functions.inc.
 *
 * usage: php admin/wrapLegacyPasswords.php /path/to/webroot
 *
 * run it only once PASSWORD_STORE_MODERN is on and deployed to every host that
 * serves logins (sandbox included: it shares the database), because older code
 * can't read a wrapped hash. take a users backup first (see DEPLOYING).
 *
 * every wrapped account's remember cookies, and any outstanding password reset
 * or email change link, stop working: they're keyed on users.password. those
 * users log in again once.
 *
 * safe to stop and rerun: each row is only changed if it still holds the
 * bare sha1 that was read. */

const BATCH = 200;

if(php_sapi_name() != "cli") {
	echo "this script can only be run from the command line\n";
	exit(1);
}
if($argc != 2 || !is_dir($argv[1])) {
	echo "usage: php ".$argv[0]." /path/to/webroot\n";
	exit(1);
}

set_include_path(rtrim($argv[1], "/"));
// not header.inc: it starts a session and redirects anything that isn't https.
require("admin/mysqlConnectionInfo.inc");
$link = openDbConnection();
require("offensive/assets/functions.inc");

if(!PASSWORD_STORE_MODERN) {
	echo "PASSWORD_STORE_MODERN is off; turn it on and deploy it everywhere first.\n";
	exit(1);
}

$lastid = 0;
$wrapped = 0;
while(true) {
	$result = mysqli_query($link, "SELECT userid, password FROM users
	                               WHERE userid > $lastid AND password REGEXP '^[0-9a-fA-F]{40}$'
	                               ORDER BY userid LIMIT ".BATCH);
	if(!$result) {
		fwrite(STDERR, mysqli_error($link)."\n");
		exit(1);
	}
	if(mysqli_num_rows($result) == 0) break;

	while($row = mysqli_fetch_assoc($result)) {
		$lastid = (int)$row['userid'];
		if(!passwordIsLegacySha1($row['password'])) continue;
		$new = mysqli_real_escape_string($link, passwordWrapLegacy($row['password']));
		$old = mysqli_real_escape_string($link, $row['password']);
		if(!mysqli_query($link, "UPDATE users SET timestamp = timestamp, password = '$new'
		                         WHERE userid = $lastid AND password = '$old' LIMIT 1")) {
			fwrite(STDERR, mysqli_error($link)."\n");
			exit(1);
		}
		$wrapped += mysqli_affected_rows($link);
	}
	echo "wrapped $wrapped so far (through userid $lastid)\n";
}
echo "done: wrapped $wrapped\n";
