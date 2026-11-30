<?php
/* fills offensive_count_cache.last_comment (see admin/database/2026-11-30.sql)
 * for uploads commented on before it existed: the newest comment with text on
 * each.  it works BATCH uploads at a time, so comment posting is only held up
 * for a moment, and skips uploads that already have a value, so it is safe to
 * stop and run again.
 *
 * usage: php admin/lastCommentBackfill.php /path/to/webroot */

const BATCH = 1000;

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

function query($sql) {
	global $link;
	if(!($result = mysqli_query($link, $sql))) {
		echo mysqli_error($link)."\n";
		exit(1);
	}
	return $result;
}

$row = mysqli_fetch_row(query("SELECT COUNT(*) FROM offensive_count_cache"));
$total = (int)$row[0];
$done = 0;
$filled = 0;
$last = -1;
// BATCH rows of the count cache at a time, by threadid. not by id range:
// stray rows with huge threadids would leave billions of empty ranges.
while(true) {
	$row = mysqli_fetch_row(query("SELECT MAX(threadid), COUNT(*) FROM
	                               (SELECT threadid FROM offensive_count_cache
	                                WHERE threadid > $last ORDER BY threadid LIMIT ".BATCH.") batch"));
	if(!$row[1]) break;
	$from = $last + 1;
	$to = (int)$row[0];
	// timestamp is ON UPDATE CURRENT_TIMESTAMP and is what "latest
	// activity" sorts by, so it has to be kept as it is.
	// a comment's timestamp never changes once it's posted (comments aren't
	// edited), so MAX(timestamp) is when the newest one was posted.
	query("UPDATE offensive_count_cache ca
	       JOIN (SELECT fileid, MAX(timestamp) AS newest FROM offensive_comments
	             WHERE fileid >= $from AND fileid <= $to AND comment <> ''
	             GROUP BY fileid) c ON c.fileid = ca.threadid
	       SET ca.last_comment = c.newest,
	           ca.timestamp = ca.timestamp
	       WHERE ca.last_comment IS NULL");
	$filled += mysqli_affected_rows($link);
	$done += (int)$row[1];
	$last = $to;
	echo "\r$done / $total uploads, $filled filled";
}
echo "\n";
?>
